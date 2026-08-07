#include "rigPython.h"

#include <fstream>
#include <memory>
#include <sstream>
#include <spdlog/spdlog.h>
#include "core/pack/PackRegistry.h"

#if defined(RIGPYTHON_HAS_EMBED)
#include <Python.h>
#endif

namespace rigkit {

rigPython::rigPython() : IPack("rigPython") {
	setDescription("Embedded Python host for artist sketches");
}

bool rigPython::init() {
	m_lastError.clear();
	m_lastStdout.clear();
#if defined(RIGPYTHON_HAS_EMBED)
	m_available = ensureInterpreter();
	if (m_available) {
		spdlog::info("[rigPython] init — CPython embed ready");
	} else {
		spdlog::warn("[rigPython] init — embed link present but interpreter failed: {}", m_lastError);
	}
#else
	m_available = false;
	m_lastError = "CPython Development.Embed not found at configure time";
	spdlog::info("[rigPython] init — {}", m_lastError);
#endif
	return true;
}

void rigPython::setup() {
	spdlog::info("[rigPython] setup — available={} libPaths={}", m_available, m_libPaths.size());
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

	// Capture stdout/stderr into StringIO for the host console.
	const char* prelude =
		"import sys, io\n"
		"_rig_out = io.StringIO()\n"
		"_rig_err = io.StringIO()\n"
		"sys.stdout = _rig_out\n"
		"sys.stderr = _rig_err\n";
	if (PyRun_SimpleString(prelude) != 0) {
		m_lastError = "failed to install stdout capture";
		PyErr_Clear();
		return false;
	}

	const int rc = PyRun_SimpleString(code.c_str());

	PyObject* mainMod = PyImport_AddModule("__main__");
	PyObject* dict = mainMod ? PyModule_GetDict(mainMod) : nullptr;
	auto pull = [&](const char* name) -> std::string {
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
	};
	m_lastStdout = pull("_rig_out");
	const std::string errText = pull("_rig_err");

	PyRun_SimpleString("import sys\nsys.stdout = sys.__stdout__\nsys.stderr = sys.__stderr__\n");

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

bool rigPython::eval(const std::string& code) {
	if (!m_available && !ensureInterpreter()) {
		m_lastError = m_lastError.empty() ? "Python not available" : m_lastError;
		return false;
	}
	m_available = true;
	return runPyString(code);
}

bool rigPython::runFile(const std::string& path) {
	std::ifstream in(path, std::ios::binary);
	if (!in) {
		m_lastError = "cannot open " + path;
		return false;
	}
	std::ostringstream ss;
	ss << in.rdbuf();
	return eval(ss.str());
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
