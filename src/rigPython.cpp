#include "rigPython.h"

#include <fstream>
#include <memory>
#include <spdlog/spdlog.h>
#include <sstream>

#if defined(RIGPYTHON_HAS_EMBED)
#include <Python.h>
#include "core/pack/PackRegistry.h"
#endif

namespace rigkit {

rigPython::rigPython() : IPack("rigPython") {}

bool rigPython::init() {
	m_lastError.clear();
	m_lastStdout.clear();
#if defined(RIGPYTHON_HAS_EMBED)
	m_available = ensureInterpreter();
	if (m_available) {
		spdlog::info("[rigPython] init - CPython embed ready");
	} else {
		spdlog::warn("[rigPython] init - embed link present but interpreter failed: {}",
					 m_lastError);
	}
#else
	m_available = false;
	m_lastError = "CPython Development.Embed not found at configure time";
	spdlog::info("[rigPython] init - {}", m_lastError);
#endif
	return true;
}

void rigPython::setup() {
	spdlog::info("[rigPython] setup - available={} libPaths={}", m_available, m_libPaths.size());
}

void rigPython::cleanup() {
#if defined(RIGPYTHON_HAS_EMBED)
	if (m_started && Py_IsInitialized()) {
		Py_FinalizeEx();
	}
#endif
	m_started = false;
	m_available = false;
}

void rigPython::addLibPath(const std::string& path) {
	if (path.empty()) {
		return;
	}
	m_libPaths.push_back(path);
	if (m_started) {
		applyLibPaths();
	}
}

bool rigPython::ensureInterpreter() {
#if !defined(RIGPYTHON_HAS_EMBED)
	return false;
#else
	if (m_started && Py_IsInitialized()) {
		return true;
	}
	PyConfig config;
	PyConfig_InitPythonConfig(&config);
	config.isolated = 1;
	config.use_environment = 0;
	PyStatus status = Py_InitializeFromConfig(&config);
	PyConfig_Clear(&config);
	if (PyStatus_Exception(status)) {
		m_lastError = status.err_msg ? status.err_msg : "Py_InitializeFromConfig failed";
		return false;
	}
	m_started = true;
	applyLibPaths();
	return true;
#endif
}

void rigPython::applyLibPaths() {
#if defined(RIGPYTHON_HAS_EMBED)
	if (!m_started || !Py_IsInitialized()) {
		return;
	}
	for (const auto& path : m_libPaths) {
		PyObject* sysPath = PySys_GetObject("path");
		if (!sysPath) {
			continue;
		}
		PyObject* p = PyUnicode_FromString(path.c_str());
		if (p) {
			PyList_Append(sysPath, p);
			Py_DECREF(p);
		}
	}
#endif
}

namespace {

#if defined(RIGPYTHON_HAS_EMBED)
bool installCapture(std::string& err) {
	const char* prelude =
		"import sys, io\n"
		"_rig_out = io.StringIO()\n"
		"_rig_err = io.StringIO()\n"
		"sys.stdout = _rig_out\n"
		"sys.stderr = _rig_err\n";
	if (PyRun_SimpleString(prelude) != 0) {
		err = "failed to install stdout capture";
		PyErr_Clear();
		return false;
	}
	return true;
}

void restoreStreams() {
	PyRun_SimpleString("import sys\nsys.stdout = sys.__stdout__\nsys.stderr = sys.__stderr__\n");
}

std::string pullCapture(const char* name) {
	PyObject* mainMod = PyImport_AddModule("__main__");
	PyObject* dict = mainMod ? PyModule_GetDict(mainMod) : nullptr;
	if (!dict) {
		return {};
	}
	PyObject* obj = PyDict_GetItemString(dict, name);
	if (!obj) {
		return {};
	}
	PyObject* getvalue = PyObject_GetAttrString(obj, "getvalue");
	if (!getvalue) {
		PyErr_Clear();
		return {};
	}
	PyObject* text = PyObject_CallObject(getvalue, nullptr);
	Py_DECREF(getvalue);
	if (!text) {
		PyErr_Clear();
		return {};
	}
	const char* s = PyUnicode_AsUTF8(text);
	std::string out = s ? s : "";
	Py_DECREF(text);
	return out;
}

std::string formatException() {
	PyObject* type = nullptr;
	PyObject* value = nullptr;
	PyObject* traceback = nullptr;
	PyErr_Fetch(&type, &value, &traceback);
	PyErr_NormalizeException(&type, &value, &traceback);
	std::string errText;
	PyObject* errMod = PyImport_ImportModule("traceback");
	if (errMod && value) {
		PyObject* format = PyObject_CallMethod(errMod, "format_exception", "OOO",
											   type ? type : Py_None, value,
											   traceback ? traceback : Py_None);
		if (format && PyList_Check(format)) {
			for (Py_ssize_t i = 0; i < PyList_Size(format); ++i) {
				PyObject* line = PyList_GetItem(format, i);
				const char* s = line ? PyUnicode_AsUTF8(line) : nullptr;
				if (s) {
					errText += s;
				}
			}
		}
		Py_XDECREF(format);
	}
	Py_XDECREF(errMod);
	Py_XDECREF(type);
	Py_XDECREF(value);
	Py_XDECREF(traceback);
	PyErr_Clear();
	return errText;
}
#endif

} // namespace

bool rigPython::runPyString(const std::string& code) {
#if !defined(RIGPYTHON_HAS_EMBED)
	(void)code;
	m_lastError = "CPython not linked";
	return false;
#else
	m_lastError.clear();
	m_lastStdout.clear();
	if (!ensureInterpreter()) {
		return false;
	}
	if (!installCapture(m_lastError)) {
		return false;
	}

	const int rc = PyRun_SimpleString(code.c_str());
	m_lastStdout = pullCapture("_rig_out");
	const std::string errText = pullCapture("_rig_err");
	restoreStreams();

	if (rc != 0) {
		m_lastError = errText.empty() ? "Python eval failed" : errText;
		PyErr_Clear();
		return false;
	}
	if (!errText.empty()) {
		m_lastStdout += errText;
	}
	return true;
#endif
}

bool rigPython::runIsolated(const std::string& code, const std::string& filename) {
#if !defined(RIGPYTHON_HAS_EMBED)
	(void)code;
	(void)filename;
	m_lastError = "CPython not linked";
	return false;
#else
	m_lastError.clear();
	m_lastStdout.clear();
	if (!ensureInterpreter()) {
		return false;
	}
	if (!installCapture(m_lastError)) {
		return false;
	}

	const std::string name = filename.empty() ? std::string("<script>") : filename;
	PyObject* compiled = Py_CompileString(code.c_str(), name.c_str(), Py_file_input);
	if (!compiled) {
		const std::string errText = formatException();
		m_lastStdout = pullCapture("_rig_out");
		const std::string captured = pullCapture("_rig_err");
		restoreStreams();
		m_lastError = !errText.empty() ? errText
									   : (!captured.empty() ? captured : "Python compile failed");
		return false;
	}

	PyObject* module = PyModule_New("relay_script");
	if (!module) {
		Py_DECREF(compiled);
		restoreStreams();
		m_lastError = "failed to create script module";
		PyErr_Clear();
		return false;
	}
	PyObject* dict = PyModule_GetDict(module);
	PyObject* builtins = PyEval_GetBuiltins();
	if (builtins) {
		PyDict_SetItemString(dict, "__builtins__", builtins);
	}
	PyObject* pyName = PyUnicode_FromString("__main__");
	PyObject* pyFile = PyUnicode_FromString(name.c_str());
	if (pyName) {
		PyDict_SetItemString(dict, "__name__", pyName);
		Py_DECREF(pyName);
	}
	if (pyFile) {
		PyDict_SetItemString(dict, "__file__", pyFile);
		Py_DECREF(pyFile);
	}

	PyObject* result = PyEval_EvalCode(compiled, dict, dict);
	Py_DECREF(compiled);
	const bool ok = result != nullptr;
	Py_XDECREF(result);

	std::string errText;
	if (!ok) {
		errText = formatException();
	}

	m_lastStdout = pullCapture("_rig_out");
	const std::string capturedErr = pullCapture("_rig_err");
	restoreStreams();
	Py_DECREF(module);

	if (!ok) {
		if (!errText.empty()) {
			m_lastError = errText;
		} else if (!capturedErr.empty()) {
			m_lastError = capturedErr;
		} else {
			m_lastError = "Python eval failed";
		}
		return false;
	}
	if (!capturedErr.empty()) {
		m_lastStdout += capturedErr;
	}
	return true;
#endif
}

bool rigPython::eval(const std::string& code) {
	if (!m_available && !ensureInterpreter()) {
		m_lastError = m_lastError.empty() ? "Python not available" : m_lastError;
		return false;
	}
	m_available = true;
	return runPyString(code);
}

bool rigPython::runSource(const std::string& code, const std::string& filename) {
	if (!m_available && !ensureInterpreter()) {
		m_lastError = m_lastError.empty() ? "Python not available" : m_lastError;
		return false;
	}
	m_available = true;
	return runIsolated(code, filename);
}

bool rigPython::runFile(const std::string& path) {
	std::ifstream in(path, std::ios::binary);
	if (!in) {
		m_lastError = "cannot open " + path;
		m_lastStdout.clear();
		return false;
	}
	std::ostringstream ss;
	ss << in.rdbuf();
	return runSource(ss.str(), path);
}

bool rigPython::getMainString(const char* name, std::string& out) const {
#if !defined(RIGPYTHON_HAS_EMBED)
	(void)name;
	(void)out;
	return false;
#else
	if (!name || !*name || !m_available) {
		return false;
	}
	PyObject* mainMod = PyImport_AddModule("__main__");
	PyObject* dict = mainMod ? PyModule_GetDict(mainMod) : nullptr;
	if (!dict) {
		return false;
	}
	PyObject* obj = PyDict_GetItemString(dict, name);
	if (!obj || !PyUnicode_Check(obj)) {
		return false;
	}
	const char* s = PyUnicode_AsUTF8(obj);
	if (!s) {
		PyErr_Clear();
		return false;
	}
	out.assign(s);
	return true;
#endif
}

} // namespace rigkit

namespace {
struct rigPythonRegistrar {
	rigPythonRegistrar() {
		rigkit::PackRegistry::instance().addFactory("rigPython", []() {
			return std::shared_ptr<rigkit::IPack>(std::make_shared<rigkit::rigPython>());
		});
	}
};
static rigPythonRegistrar rigPython_auto_reg;
} // namespace
