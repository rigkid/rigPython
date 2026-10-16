#include "SketchBindings.h"

#include "ecs/MEcs.h"
#include "packs/rigComponent/src/rig.h"
#include "packs/rigProject/src/rig/pages.h"
#include "packs/rigPython/src/rigPython.h"

#include <vector>

#if defined(RIGPYTHON_HAS_EMBED)
#include <Python.h>
#endif

namespace sketch {
namespace {

#if defined(RIGPYTHON_HAS_EMBED)

bool requireRt(const char* fn) {
	if (rig::currentEcs()) {
		return true;
	}
	PyErr_Format(PyExc_RuntimeError, "rig.%s: no ECS", fn);
	return false;
}

bool parseColor(PyObject* args, bool* isNone, float* r, float* g, float* b, float* a) {
	*isNone = false;
	*a = 1.f;
	const Py_ssize_t n = PyTuple_GET_SIZE(args);
	if (n == 1 && PyTuple_GET_ITEM(args, 0) == Py_None) {
		*isNone = true;
		return true;
	}
	if (n == 1) {
		double gray = 0;
		if (!PyArg_ParseTuple(args, "d", &gray)) {
			return false;
		}
		*r = *g = *b = static_cast<float>(gray);
		return true;
	}
	if (n == 2) {
		double gray = 0, alpha = 1;
		if (!PyArg_ParseTuple(args, "dd", &gray, &alpha)) {
			return false;
		}
		*r = *g = *b = static_cast<float>(gray);
		*a = static_cast<float>(alpha);
		return true;
	}
	if (n == 3) {
		double cr = 0, cg = 0, cb = 0;
		if (!PyArg_ParseTuple(args, "ddd", &cr, &cg, &cb)) {
			return false;
		}
		*r = static_cast<float>(cr);
		*g = static_cast<float>(cg);
		*b = static_cast<float>(cb);
		return true;
	}
	if (n == 4) {
		double cr = 0, cg = 0, cb = 0, ca = 1;
		if (!PyArg_ParseTuple(args, "dddd", &cr, &cg, &cb, &ca)) {
			return false;
		}
		*r = static_cast<float>(cr);
		*g = static_cast<float>(cg);
		*b = static_cast<float>(cb);
		*a = static_cast<float>(ca);
		return true;
	}
	PyErr_SetString(PyExc_TypeError, "expected None, gray, (gray, a), (r, g, b), or (r, g, b, a)");
	return false;
}

bool parsePoint(PyObject* obj, double* x, double* y) {
	return PyArg_ParseTuple(obj, "dd", x, y) != 0;
}

void placeCreated(entt::entity e) {
	if (auto* ecs = rig::currentEcs()) {
		rig::placeOnPage(*ecs, e);
	}
}

PyObject* py_fill(PyObject*, PyObject* args) {
	if (!requireRt("fill")) {
		return nullptr;
	}
	bool none = false;
	float r = 1, g = 1, b = 1, a = 1;
	if (!parseColor(args, &none, &r, &g, &b, &a)) {
		return nullptr;
	}
	if (none) {
		rig::noFill();
	} else {
		rig::setFill(r, g, b, a);
	}
	Py_RETURN_NONE;
}

PyObject* py_stroke(PyObject*, PyObject* args) {
	if (!requireRt("stroke")) {
		return nullptr;
	}
	bool none = false;
	float r = 0, g = 0, b = 0, a = 1;
	if (!parseColor(args, &none, &r, &g, &b, &a)) {
		return nullptr;
	}
	if (none) {
		rig::noStroke();
	} else {
		rig::setStroke(r, g, b, a);
	}
	Py_RETURN_NONE;
}

PyObject* py_strokeWidth(PyObject*, PyObject* args) {
	if (!requireRt("strokeWidth")) {
		return nullptr;
	}
	double w = 1;
	if (!PyArg_ParseTuple(args, "d", &w)) {
		return nullptr;
	}
	rig::setStrokeWidth(static_cast<float>(w));
	Py_RETURN_NONE;
}

PyObject* py_fillOpacity(PyObject*, PyObject* args) {
	if (!requireRt("fillOpacity")) {
		return nullptr;
	}
	double o = 1;
	if (!PyArg_ParseTuple(args, "d", &o)) {
		return nullptr;
	}
	rig::setFillOpacity(static_cast<float>(o));
	Py_RETURN_NONE;
}

PyObject* py_noFill(PyObject*, PyObject*) {
	if (!requireRt("noFill")) {
		return nullptr;
	}
	rig::noFill();
	Py_RETURN_NONE;
}

PyObject* py_noStroke(PyObject*, PyObject*) {
	if (!requireRt("noStroke")) {
		return nullptr;
	}
	rig::noStroke();
	Py_RETURN_NONE;
}

PyObject* py_pushMatrix(PyObject*, PyObject*) {
	if (!requireRt("pushMatrix")) {
		return nullptr;
	}
	rig::pushMatrix();
	Py_RETURN_NONE;
}

PyObject* py_popMatrix(PyObject*, PyObject*) {
	if (!requireRt("popMatrix")) {
		return nullptr;
	}
	rig::popMatrix();
	Py_RETURN_NONE;
}

PyObject* py_resetMatrix(PyObject*, PyObject*) {
	if (!requireRt("resetMatrix")) {
		return nullptr;
	}
	rig::resetMatrix();
	Py_RETURN_NONE;
}

PyObject* py_translate(PyObject*, PyObject* args) {
	if (!requireRt("translate")) {
		return nullptr;
	}
	double x = 0, y = 0;
	if (!PyArg_ParseTuple(args, "dd", &x, &y)) {
		return nullptr;
	}
	rig::translate(static_cast<float>(x), static_cast<float>(y));
	Py_RETURN_NONE;
}

PyObject* py_rotate(PyObject*, PyObject* args) {
	if (!requireRt("rotate")) {
		return nullptr;
	}
	double angle = 0;
	if (!PyArg_ParseTuple(args, "d", &angle)) {
		return nullptr;
	}
	rig::rotate(static_cast<float>(angle));
	Py_RETURN_NONE;
}

PyObject* py_scale(PyObject*, PyObject* args) {
	if (!requireRt("scale")) {
		return nullptr;
	}
	double sx = 1, sy = 1;
	const Py_ssize_t n = PyTuple_GET_SIZE(args);
	if (n == 1) {
		if (!PyArg_ParseTuple(args, "d", &sx)) {
			return nullptr;
		}
		rig::scale(static_cast<float>(sx));
	} else if (!PyArg_ParseTuple(args, "dd", &sx, &sy)) {
		return nullptr;
	} else {
		rig::scale(static_cast<float>(sx), static_cast<float>(sy));
	}
	Py_RETURN_NONE;
}

PyObject* py_circle(PyObject*, PyObject* args) {
	if (!requireRt("circle")) {
		return nullptr;
	}
	double x = 0, y = 0, r = 1;
	if (!PyArg_ParseTuple(args, "ddd", &x, &y, &r)) {
		return nullptr;
	}
	rig::circle(static_cast<float>(x), static_cast<float>(y), static_cast<float>(r));
	Py_RETURN_NONE;
}

PyObject* py_rect(PyObject*, PyObject* args) {
	if (!requireRt("rect")) {
		return nullptr;
	}
	double x = 0, y = 0, w = 1, h = 1;
	if (!PyArg_ParseTuple(args, "dddd", &x, &y, &w, &h)) {
		return nullptr;
	}
	rig::rect(static_cast<float>(x), static_cast<float>(y), static_cast<float>(w),
			  static_cast<float>(h));
	Py_RETURN_NONE;
}

PyObject* py_ellipse(PyObject*, PyObject* args) {
	if (!requireRt("ellipse")) {
		return nullptr;
	}
	double x = 0, y = 0, w = 1, h = 1;
	if (!PyArg_ParseTuple(args, "dddd", &x, &y, &w, &h)) {
		return nullptr;
	}
	rig::ellipse(static_cast<float>(x), static_cast<float>(y), static_cast<float>(w),
				 static_cast<float>(h));
	Py_RETURN_NONE;
}

PyObject* py_oval(PyObject*, PyObject* args) {
	if (!requireRt("oval")) {
		return nullptr;
	}
	double x = 0, y = 0, w = 1, h = 1;
	if (!PyArg_ParseTuple(args, "dddd", &x, &y, &w, &h)) {
		return nullptr;
	}
	rig::oval(static_cast<float>(x), static_cast<float>(y), static_cast<float>(w),
			  static_cast<float>(h));
	Py_RETURN_NONE;
}

PyObject* py_line(PyObject*, PyObject* args) {
	if (!requireRt("line")) {
		return nullptr;
	}
	double x1 = 0, y1 = 0, x2 = 0, y2 = 0;
	const Py_ssize_t n = PyTuple_GET_SIZE(args);
	if (n == 4) {
		if (!PyArg_ParseTuple(args, "dddd", &x1, &y1, &x2, &y2)) {
			return nullptr;
		}
	} else if (n == 2) {
		PyObject* a = PyTuple_GET_ITEM(args, 0);
		PyObject* b = PyTuple_GET_ITEM(args, 1);
		if (!parsePoint(a, &x1, &y1) || !parsePoint(b, &x2, &y2)) {
			PyErr_SetString(PyExc_TypeError, "line((x1, y1), (x2, y2)) or line(x1, y1, x2, y2)");
			return nullptr;
		}
	} else {
		PyErr_SetString(PyExc_TypeError, "line((x1, y1), (x2, y2)) or line(x1, y1, x2, y2)");
		return nullptr;
	}
	rig::line(static_cast<float>(x1), static_cast<float>(y1), static_cast<float>(x2),
			  static_cast<float>(y2));
	Py_RETURN_NONE;
}

PyObject* py_triangle(PyObject*, PyObject* args) {
	if (!requireRt("triangle")) {
		return nullptr;
	}
	double x1 = 0, y1 = 0, x2 = 0, y2 = 0, x3 = 0, y3 = 0;
	if (!PyArg_ParseTuple(args, "dddddd", &x1, &y1, &x2, &y2, &x3, &y3)) {
		return nullptr;
	}
	rig::triangle(static_cast<float>(x1), static_cast<float>(y1), static_cast<float>(x2),
				  static_cast<float>(y2), static_cast<float>(x3), static_cast<float>(y3));
	Py_RETURN_NONE;
}

PyObject* py_polygon(PyObject*, PyObject* args) {
	if (!requireRt("polygon")) {
		return nullptr;
	}
	const Py_ssize_t n = PyTuple_GET_SIZE(args);
	if (n < 3) {
		PyErr_SetString(PyExc_TypeError, "polygon needs three or more (x, y) points");
		return nullptr;
	}
	std::vector<glm::vec2> pts;
	pts.reserve(static_cast<size_t>(n));
	for (Py_ssize_t i = 0; i < n; ++i) {
		double x = 0, y = 0;
		if (!parsePoint(PyTuple_GET_ITEM(args, i), &x, &y)) {
			PyErr_SetString(PyExc_TypeError, "polygon points are (x, y) tuples");
			return nullptr;
		}
		pts.push_back({static_cast<float>(x), static_cast<float>(y)});
	}
	rig::polygon(pts);
	Py_RETURN_NONE;
}

PyObject* py_regularPolygon(PyObject*, PyObject* args) {
	if (!requireRt("regularPolygon")) {
		return nullptr;
	}
	double x = 0, y = 0, r = 1, sides = 6, rot = 0;
	if (!PyArg_ParseTuple(args, "dddd|d", &x, &y, &r, &sides, &rot)) {
		return nullptr;
	}
	rig::regularPolygon(static_cast<float>(x), static_cast<float>(y), static_cast<float>(r),
						static_cast<int>(sides), static_cast<float>(rot));
	Py_RETURN_NONE;
}

PyObject* py_star(PyObject*, PyObject* args) {
	if (!requireRt("star")) {
		return nullptr;
	}
	double x = 0, y = 0, r = 1, inner = 0.4, points = 5, rot = 0;
	if (!PyArg_ParseTuple(args, "dddd|dd", &x, &y, &r, &inner, &points, &rot)) {
		return nullptr;
	}
	rig::star(static_cast<float>(x), static_cast<float>(y), static_cast<float>(r),
			  static_cast<float>(inner), static_cast<int>(points), static_cast<float>(rot));
	Py_RETURN_NONE;
}

PyObject* py_arc(PyObject*, PyObject* args) {
	if (!requireRt("arc")) {
		return nullptr;
	}
	double x = 0, y = 0, r = 1, start = 0, end = 90;
	int pie = 0;
	if (!PyArg_ParseTuple(args, "ddddd|p", &x, &y, &r, &start, &end, &pie)) {
		return nullptr;
	}
	rig::arc(static_cast<float>(x), static_cast<float>(y), static_cast<float>(r),
			 static_cast<float>(start), static_cast<float>(end), pie != 0);
	Py_RETURN_NONE;
}

PyObject* py_ring(PyObject*, PyObject* args) {
	if (!requireRt("ring")) {
		return nullptr;
	}
	double x = 0, y = 0, outer = 1, inner = 0.5;
	if (!PyArg_ParseTuple(args, "dddd", &x, &y, &outer, &inner)) {
		return nullptr;
	}
	rig::ring(static_cast<float>(x), static_cast<float>(y), static_cast<float>(outer),
			  static_cast<float>(inner));
	Py_RETURN_NONE;
}

PyObject* py_beginPath(PyObject*, PyObject*) {
	if (!requireRt("beginPath")) {
		return nullptr;
	}
	rig::beginPath();
	Py_RETURN_NONE;
}

PyObject* py_moveTo(PyObject*, PyObject* args) {
	if (!requireRt("moveTo")) {
		return nullptr;
	}
	double x = 0, y = 0;
	if (!PyArg_ParseTuple(args, "dd", &x, &y)) {
		return nullptr;
	}
	rig::moveTo(static_cast<float>(x), static_cast<float>(y));
	Py_RETURN_NONE;
}

PyObject* py_lineTo(PyObject*, PyObject* args) {
	if (!requireRt("lineTo")) {
		return nullptr;
	}
	double x = 0, y = 0;
	if (!PyArg_ParseTuple(args, "dd", &x, &y)) {
		return nullptr;
	}
	rig::lineTo(static_cast<float>(x), static_cast<float>(y));
	Py_RETURN_NONE;
}

PyObject* py_curveTo(PyObject*, PyObject* args) {
	if (!requireRt("curveTo")) {
		return nullptr;
	}
	double x1 = 0, y1 = 0, x2 = 0, y2 = 0, x3 = 0, y3 = 0;
	if (!PyArg_ParseTuple(args, "dddddd", &x1, &y1, &x2, &y2, &x3, &y3)) {
		return nullptr;
	}
	rig::curveTo(static_cast<float>(x1), static_cast<float>(y1), static_cast<float>(x2),
				 static_cast<float>(y2), static_cast<float>(x3), static_cast<float>(y3));
	Py_RETURN_NONE;
}

PyObject* py_closePath(PyObject*, PyObject*) {
	if (!requireRt("closePath")) {
		return nullptr;
	}
	rig::closePath();
	Py_RETURN_NONE;
}

PyObject* py_drawPath(PyObject*, PyObject*) {
	if (!requireRt("drawPath")) {
		return nullptr;
	}
	rig::drawPath();
	Py_RETURN_NONE;
}

PyObject* py_page(PyObject*, PyObject* args) {
	if (!requireRt("page")) {
		return nullptr;
	}
	double w = 1920, h = 1080;
	const char* unit = "";
	const Py_ssize_t n = PyTuple_GET_SIZE(args);
	if (n == 0) {
		// CPage defaults
	} else if (n == 2) {
		if (!PyArg_ParseTuple(args, "dd", &w, &h)) {
			return nullptr;
		}
	} else if (n == 3) {
		if (!PyArg_ParseTuple(args, "dds", &w, &h, &unit)) {
			return nullptr;
		}
	} else {
		PyErr_SetString(PyExc_TypeError, "page() or page(w, h) or page(w, h, unit)");
		return nullptr;
	}
	rig::makePage(*rig::currentEcs(), static_cast<float>(w), static_cast<float>(h), unit);
	rig::resetMatrix();
	Py_RETURN_NONE;
}

PyObject* py_setPage(PyObject*, PyObject* args) {
	if (!requireRt("setPage")) {
		return nullptr;
	}
	int index = 0;
	if (!PyArg_ParseTuple(args, "i", &index)) {
		return nullptr;
	}
	rig::setPage(index);
	Py_RETURN_NONE;
}

PyObject* py_clear(PyObject*, PyObject*) {
	rig::clearSketch();
	rig::clearPages();
	Py_RETURN_NONE;
}

PyMethodDef kMethods[] = {
	{"fill", py_fill, METH_VARARGS, "fill(None|gray|r,g,b[,a])"},
	{"stroke", py_stroke, METH_VARARGS, "stroke(None|gray|r,g,b[,a])"},
	{"strokeWidth", py_strokeWidth, METH_VARARGS, "strokeWidth(w)"},
	{"fillOpacity", py_fillOpacity, METH_VARARGS, "fillOpacity(a) - scales fill alpha"},
	{"noFill", py_noFill, METH_NOARGS, "noFill()"},
	{"noStroke", py_noStroke, METH_NOARGS, "noStroke()"},
	{"pushMatrix", py_pushMatrix, METH_NOARGS, "pushMatrix()"},
	{"popMatrix", py_popMatrix, METH_NOARGS, "popMatrix()"},
	{"save", py_pushMatrix, METH_NOARGS, "save() - same as pushMatrix"},
	{"restore", py_popMatrix, METH_NOARGS, "restore() - same as popMatrix"},
	{"resetMatrix", py_resetMatrix, METH_NOARGS, "resetMatrix()"},
	{"translate", py_translate, METH_VARARGS, "translate(x, y)"},
	{"rotate", py_rotate, METH_VARARGS, "rotate(radians) - Graphics / glm"},
	{"scale", py_scale, METH_VARARGS, "scale(s) or scale(sx, sy)"},
	{"circle", py_circle, METH_VARARGS, "circle(x, y, r) - centre"},
	{"rect", py_rect, METH_VARARGS, "rect(x, y, w, h) - top-left"},
	{"ellipse", py_ellipse, METH_VARARGS, "ellipse(x, y, w, h) - centre"},
	{"oval", py_oval, METH_VARARGS, "oval(x, y, w, h) - top-left ellipse"},
	{"line", py_line, METH_VARARGS, "line(x1,y1,x2,y2) or line((x1,y1),(x2,y2))"},
	{"triangle", py_triangle, METH_VARARGS, "triangle(x1,y1,x2,y2,x3,y3)"},
	{"polygon", py_polygon, METH_VARARGS, "polygon((x,y), ...)"},
	{"regularPolygon", py_regularPolygon, METH_VARARGS,
	 "regularPolygon(x, y, r, sides[, rotationDegrees])"},
	{"star", py_star, METH_VARARGS, "star(x, y, r, inner[, points[, rotationDegrees]])"},
	{"arc", py_arc, METH_VARARGS, "arc(x, y, r, startDeg, endDeg[, pie])"},
	{"ring", py_ring, METH_VARARGS, "ring(x, y, outer, inner)"},
	{"beginPath", py_beginPath, METH_NOARGS, "beginPath()"},
	{"moveTo", py_moveTo, METH_VARARGS, "moveTo(x, y)"},
	{"lineTo", py_lineTo, METH_VARARGS, "lineTo(x, y)"},
	{"curveTo", py_curveTo, METH_VARARGS, "curveTo(c1x,c1y,c2x,c2y,x,y) - end point only"},
	{"closePath", py_closePath, METH_NOARGS, "closePath()"},
	{"drawPath", py_drawPath, METH_NOARGS, "drawPath() - paint current path"},
	{"page", py_page, METH_VARARGS, "page() or page(w, h[, unit]) - rig::makePage"},
	{"setPage", py_setPage, METH_VARARGS, "setPage(index) - place later shapes on that page"},
	{"clear", py_clear, METH_NOARGS, "clear() - destroy sketch entities"},
	{nullptr, nullptr, 0, nullptr},
};

PyModuleDef kModule = {
	PyModuleDef_HEAD_INIT,
	"rig",
	"Retained fill/stroke, matrix, path, and stacked CPage; primitives write ECS shapes",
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
	if (ecs) {
		rig::setEcs(ecs);
	}
	rig::setSketchEntityHook(&placeCreated);
	rig::resetSketch();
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
	rig::clearSketch();
	rig::clearPages();
#endif
}

int shapeCount() {
#if defined(RIGPYTHON_HAS_EMBED)
	return rig::sketchShapeCount();
#else
	return 0;
#endif
}

} // namespace sketch
