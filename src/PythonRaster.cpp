#include "PythonRaster.h"

#include <cstring>
#include <unordered_map>

#if defined(RIGPYTHON_HAS_EMBED)
#include <Python.h>
#endif

namespace rigkit {
namespace python {
namespace {

#if defined(RIGPYTHON_HAS_EMBED)

/// Helper functions every raster script starts with. They read the current
/// frame through the `_src` / `_out` / `_w` / `_h` names refreshed per frame,
/// so the same function objects keep working as buffers change. `print`
/// goes to a throwaway buffer: a live draw must never flood the console.
constexpr const char* kRasterPrelude =
	"import sys as _sys, io as _io, math\n"
	"_sys.stdout = _io.StringIO()\n"
	"_sys.stderr = _io.StringIO()\n"
	"\n"
	"def get_src(x, y):\n"
	"    if 0 <= x < _w and 0 <= y < _h:\n"
	"        i = (y * _w + x) * 4\n"
	"        return (_src[i], _src[i + 1], _src[i + 2], _src[i + 3])\n"
	"    return (0, 0, 0, 0)\n"
	"\n"
	"def get(x, y):\n"
	"    if 0 <= x < _w and 0 <= y < _h:\n"
	"        i = (y * _w + x) * 4\n"
	"        return (_out[i], _out[i + 1], _out[i + 2], _out[i + 3])\n"
	"    return (0, 0, 0, 0)\n"
	"\n"
	"def _clamp(v):\n"
	"    return 0 if v < 0 else (255 if v > 255 else int(v))\n"
	"\n"
	"def set(x, y, r, g, b, a=255, size=1):\n"
	"    # Inlined clamps: four helper calls per pixel measurably cost.\n"
	"    rr = 0 if r < 0 else (255 if r > 255 else int(r))\n"
	"    gg = 0 if g < 0 else (255 if g > 255 else int(g))\n"
	"    bb = 0 if b < 0 else (255 if b > 255 else int(b))\n"
	"    aa = 0 if a < 0 else (255 if a > 255 else int(a))\n"
	"    n = 1 if size is None else max(1, int(size))\n"
	"    if n == 1:\n"
	"        if 0 <= x < _w and 0 <= y < _h:\n"
	"            i = (y * _w + x) * 4\n"
	"            _out[i] = rr\n"
	"            _out[i + 1] = gg\n"
	"            _out[i + 2] = bb\n"
	"            _out[i + 3] = aa\n"
	"        return\n"
	"    # Block paint: one C slice-fill per row, not a Python loop per pixel.\n"
	"    x0 = 0 if x < 0 else x\n"
	"    y0 = 0 if y < 0 else y\n"
	"    x1 = _w if x + n > _w else x + n\n"
	"    y1 = _h if y + n > _h else y + n\n"
	"    if x0 >= x1 or y0 >= y1:\n"
	"        return\n"
	"    chunk = bytes((rr, gg, bb, aa)) * (x1 - x0)\n"
	"    span = len(chunk)\n"
	"    for yy in range(y0, y1):\n"
	"        start = (yy * _w + x0) * 4\n"
	"        _out[start:start + span] = chunk\n"
	"\n"
	"def fill(r, g, b, a=255):\n"
	"    _out[:] = bytes((_clamp(r), _clamp(g), _clamp(b), _clamp(a))) * (_w * _h)\n";

/// One layer's interpreter state: compiled code + variables that persist
/// between frames. Both reset together when the script text changes.
struct ScriptSlot {
	std::string source;
	PyObject* code = nullptr;	 ///< Compiled code object (owned).
	PyObject* globals = nullptr; ///< Persistent globals dict (owned).
};

std::unordered_map<uint32_t, ScriptSlot>& scriptSlots() {
	static std::unordered_map<uint32_t, ScriptSlot> slots;
	return slots;
}

void dropSlot(ScriptSlot& slot) {
	Py_XDECREF(slot.code);
	Py_XDECREF(slot.globals);
	slot.code = nullptr;
	slot.globals = nullptr;
	slot.source.clear();
}

/// The interpreter is owned by the rigPython pack when it runs; if a host
/// calls the bridge without the pack, start the same isolated interpreter
/// here rather than failing. Never finalized from this file.
bool ensureInterpreterRunning() {
	if (Py_IsInitialized()) {
		return true;
	}
	PyConfig config;
	PyConfig_InitPythonConfig(&config);
	config.isolated = 1;
	config.use_environment = 0;
	PyStatus status = Py_InitializeFromConfig(&config);
	PyConfig_Clear(&config);
	return !PyStatus_Exception(status);
}

/// Format the current Python error as a traceback string and clear it.
std::string takePythonError() {
	PyObject* type = nullptr;
	PyObject* value = nullptr;
	PyObject* tb = nullptr;
	PyErr_Fetch(&type, &value, &tb);
	if (!type) {
		return "unknown Python error";
	}
	PyErr_NormalizeException(&type, &value, &tb);
	std::string out;
	PyObject* tbModule = PyImport_ImportModule("traceback");
	if (tbModule && value) {
		PyObject* lines = PyObject_CallMethod(tbModule, "format_exception", "OOO", type, value,
											  tb ? tb : Py_None);
		if (lines) {
			const Py_ssize_t n = PyList_Size(lines);
			for (Py_ssize_t i = 0; i < n; ++i) {
				PyObject* line = PyList_GetItem(lines, i);
				const char* s = line ? PyUnicode_AsUTF8(line) : nullptr;
				if (s) {
					out += s;
				}
			}
			Py_DECREF(lines);
		} else {
			PyErr_Clear();
		}
	}
	Py_XDECREF(tbModule);
	if (out.empty() && value) {
		PyObject* text = PyObject_Str(value);
		const char* s = text ? PyUnicode_AsUTF8(text) : nullptr;
		out = s ? s : "Python error";
		Py_XDECREF(text);
	}
	Py_XDECREF(type);
	Py_XDECREF(value);
	Py_XDECREF(tb);
	while (!out.empty() && (out.back() == '\n' || out.back() == '\r')) {
		out.pop_back();
	}
	return out;
}

bool setDictInt(PyObject* dict, const char* name, long value) {
	PyObject* obj = PyLong_FromLong(value);
	if (!obj) {
		return false;
	}
	const bool ok = PyDict_SetItemString(dict, name, obj) == 0;
	Py_DECREF(obj);
	return ok;
}

#endif // RIGPYTHON_HAS_EMBED

} // namespace

bool runRasterScript(const std::string& script, uint32_t key, const RasterView& view,
					 std::string& err) {
	err.clear();
#if !defined(RIGPYTHON_HAS_EMBED)
	(void)script;
	(void)key;
	(void)view;
	err = "this build has no embedded CPython (Development.Embed was not found)";
	return false;
#else
	if (!view.src || !view.out || view.w <= 0 || view.h <= 0) {
		err = "empty raster";
		return false;
	}
	if (!ensureInterpreterRunning()) {
		err = "CPython interpreter failed to start";
		PyErr_Clear();
		return false;
	}
	const size_t byteCount = static_cast<size_t>(view.w) * static_cast<size_t>(view.h) * 4u;

	ScriptSlot& slot = scriptSlots()[key];
	if (slot.source != script || !slot.code) {
		dropSlot(slot);
		slot.source = script;
		slot.code = Py_CompileString(script.c_str(), "<python layer>", Py_file_input);
		if (!slot.code) {
			err = takePythonError();
			slot.source.clear();
			return false;
		}
		slot.globals = PyDict_New();
		if (!slot.globals) {
			err = takePythonError();
			dropSlot(slot);
			return false;
		}
		PyDict_SetItemString(slot.globals, "__builtins__", PyEval_GetBuiltins());
		if (PyRun_String(kRasterPrelude, Py_file_input, slot.globals, slot.globals) == nullptr) {
			err = takePythonError();
			dropSlot(slot);
			return false;
		}
	}

	// Refresh this frame's names. `src` is immutable bytes; `out` is a fresh
	// bytearray seeded from the caller's prefilled output, read back below.
	PyObject* srcObj = PyBytes_FromStringAndSize(reinterpret_cast<const char*>(view.src),
												 static_cast<Py_ssize_t>(byteCount));
	PyObject* outObj = PyByteArray_FromStringAndSize(reinterpret_cast<const char*>(view.out),
													 static_cast<Py_ssize_t>(byteCount));
	PyObject* timeObj = PyFloat_FromDouble(view.time);
	PyObject* frameObj = PyLong_FromLong(view.frame);
	bool fed = srcObj && outObj && timeObj && frameObj;
	if (fed) {
		fed = PyDict_SetItemString(slot.globals, "_src", srcObj) == 0 &&
			  PyDict_SetItemString(slot.globals, "src", srcObj) == 0 &&
			  PyDict_SetItemString(slot.globals, "_out", outObj) == 0 &&
			  PyDict_SetItemString(slot.globals, "out", outObj) == 0 &&
			  setDictInt(slot.globals, "_w", view.w) && setDictInt(slot.globals, "w", view.w) &&
			  setDictInt(slot.globals, "_h", view.h) && setDictInt(slot.globals, "h", view.h) &&
			  PyDict_SetItemString(slot.globals, "time", timeObj) == 0 &&
			  PyDict_SetItemString(slot.globals, "frame", frameObj) == 0;
	}
	Py_XDECREF(srcObj);
	Py_XDECREF(outObj);
	Py_XDECREF(timeObj);
	Py_XDECREF(frameObj);
	if (!fed) {
		err = takePythonError();
		return false;
	}

	PyObject* result = PyEval_EvalCode(slot.code, slot.globals, slot.globals);
	if (!result) {
		err = takePythonError();
		// Restore the real stdout the prelude replaced, then report.
		PyRun_SimpleString(
			"import sys\nsys.stdout = sys.__stdout__\nsys.stderr = sys.__stderr__\n");
		return false;
	}
	Py_DECREF(result);
	PyRun_SimpleString("import sys\nsys.stdout = sys.__stdout__\nsys.stderr = sys.__stderr__\n");

	// Read the result back: normally the bytearray we fed in (mutated via
	// set()/indexing); accept a same-sized replacement bound to `out` too.
	PyObject* produced = PyDict_GetItemString(slot.globals, "out");
	if (!produced || !PyByteArray_Check(produced) ||
		static_cast<size_t>(PyByteArray_GET_SIZE(produced)) != byteCount) {
		produced = PyDict_GetItemString(slot.globals, "_out");
	}
	if (!produced || !PyByteArray_Check(produced) ||
		static_cast<size_t>(PyByteArray_GET_SIZE(produced)) != byteCount) {
		err = "script replaced `out` with something that is not a full picture";
		return false;
	}
	std::memcpy(view.out, PyByteArray_AS_STRING(produced), byteCount);
	return true;
#endif
}

void clearRasterScript(uint32_t key) {
#if defined(RIGPYTHON_HAS_EMBED)
	auto& slots = scriptSlots();
	if (const auto it = slots.find(key); it != slots.end()) {
		if (Py_IsInitialized()) {
			dropSlot(it->second);
		}
		slots.erase(it);
	}
#else
	(void)key;
#endif
}

} // namespace python
} // namespace rigkit
