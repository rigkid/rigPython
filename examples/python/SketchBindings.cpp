#include "SketchBindings.h"

#include <vector>

#include "ecs/MEcs.h"
#include "packs/rigComponent/src/rig.h"
#include "packs/rigPython/src/rigPython.h"

#if defined(RIGPYTHON_HAS_EMBED)
#include <Python.h>
#endif

namespace sketch {
namespace {

#if defined(RIGPYTHON_HAS_EMBED)

struct Runtime {
	rigkit::MEcs* ecs = nullptr;
	std::vector<entt::entity> entities;
};

Runtime* g_rt = nullptr;

void destroyTracked() {
	if (!g_rt || !g_rt->ecs) {
		return;
	}
	for (auto e : g_rt->entities) {
		if (g_rt->ecs->registry().valid(e)) {
			g_rt->ecs->destroyEntity(e);
		}
	}
	g_rt->entities.clear();
}

PyObject* py_circle(PyObject*, PyObject* args) {
	double x = 0, y = 0, r = 1, cr = 1, cg = 1, cb = 1;
	if (!PyArg_ParseTuple(args, "dddddd", &x, &y, &r, &cr, &cg, &cb)) {
		return nullptr;
	}
	if (!g_rt || !g_rt->ecs) {
		PyErr_SetString(PyExc_RuntimeError, "rig.circle: no ECS");
		return nullptr;
	}
	const auto e = rig::makeCircle(
		static_cast<float>(x), static_cast<float>(y), static_cast<float>(r),
		rig::fill(static_cast<float>(cr), static_cast<float>(cg), static_cast<float>(cb)));
	g_rt->entities.push_back(e);
	Py_RETURN_NONE;
}

PyObject* py_rect(PyObject*, PyObject* args) {
	double x = 0, y = 0, w = 1, h = 1, cr = 1, cg = 1, cb = 1;
	if (!PyArg_ParseTuple(args, "ddddddd", &x, &y, &w, &h, &cr, &cg, &cb)) {
		return nullptr;
	}
	if (!g_rt || !g_rt->ecs) {
		PyErr_SetString(PyExc_RuntimeError, "rig.rect: no ECS");
		return nullptr;
	}
	const auto e = rig::makeRect(
		static_cast<float>(x), static_cast<float>(y), static_cast<float>(w), static_cast<float>(h),
		rig::fill(static_cast<float>(cr), static_cast<float>(cg), static_cast<float>(cb)));
	g_rt->entities.push_back(e);
	Py_RETURN_NONE;
}

PyObject* py_line(PyObject*, PyObject* args) {
	double x1 = 0, y1 = 0, x2 = 0, y2 = 0, cr = 1, cg = 1, cb = 1;
	if (!PyArg_ParseTuple(args, "ddddddd", &x1, &y1, &x2, &y2, &cr, &cg, &cb)) {
		return nullptr;
	}
	if (!g_rt || !g_rt->ecs) {
		PyErr_SetString(PyExc_RuntimeError, "rig.line: no ECS");
		return nullptr;
	}
	const auto e = rig::makeLine(static_cast<float>(x1), static_cast<float>(y1),
								 static_cast<float>(x2), static_cast<float>(y2),
								 rig::stroke(static_cast<float>(cr), static_cast<float>(cg),
											 static_cast<float>(cb), 1.f, 2.f));
	g_rt->entities.push_back(e);
	Py_RETURN_NONE;
}

PyObject* py_clear(PyObject*, PyObject*) {
	destroyTracked();
	Py_RETURN_NONE;
}

PyMethodDef kMethods[] = {
	{"circle", py_circle, METH_VARARGS, "circle(x, y, r, cr, cg, cb)"},
	{"rect", py_rect, METH_VARARGS, "rect(x, y, w, h, cr, cg, cb)"},
	{"line", py_line, METH_VARARGS, "line(x1, y1, x2, y2, cr, cg, cb)"},
	{"clear", py_clear, METH_NOARGS, "clear() — destroy sketch entities"},
	{nullptr, nullptr, 0, nullptr},
};

PyModuleDef kModule = {
	PyModuleDef_HEAD_INIT,
	"rig",
	"python hero 2D helpers",
	-1,
	kMethods,
	nullptr,
	nullptr,
	nullptr,
	nullptr,
};

bool injectModule() {
	if (!Py_IsInitialized()) {
		return false;
	}
	PyObject* name = PyUnicode_FromString("rig");
	PyObject* existing = name ? PyImport_GetModule(name) : nullptr;
	Py_XDECREF(name);
	if (existing) {
		Py_DECREF(existing);
		return true;
	}
	PyObject* mod = PyModule_Create(&kModule);
	if (!mod) {
		return false;
	}
	PyObject* sysModules = PyImport_GetModuleDict();
	if (!sysModules || PyDict_SetItemString(sysModules, "rig", mod) != 0) {
		Py_DECREF(mod);
		return false;
	}
	Py_DECREF(mod);
	return true;
}

#endif

} // namespace

bool install(rigkit::rigPython& py, rigkit::MEcs* ecs, std::string* err) {
#if !defined(RIGPYTHON_HAS_EMBED)
	(void)py;
	(void)ecs;
	if (err) {
		*err = "CPython Development.Embed not found at configure time";
	}
	return false;
#else
	if (!py.available()) {
		if (err) {
			*err = py.lastError().empty() ? "Python not available" : py.lastError();
		}
		return false;
	}
	if (!py.eval("pass")) {
		if (err) {
			*err = py.lastError();
		}
		return false;
	}
	static Runtime rt;
	rt.ecs = ecs;
	g_rt = &rt;
	if (!injectModule()) {
		if (err) {
			*err = "failed to inject rig module";
		}
		return false;
	}
	if (!py.eval("import rig")) {
		if (err) {
			*err = py.lastError();
		}
		return false;
	}
	return true;
#endif
}

void clear() {
#if defined(RIGPYTHON_HAS_EMBED)
	destroyTracked();
#endif
}

int shapeCount() {
#if defined(RIGPYTHON_HAS_EMBED)
	return g_rt ? static_cast<int>(g_rt->entities.size()) : 0;
#else
	return 0;
#endif
}

} // namespace sketch
