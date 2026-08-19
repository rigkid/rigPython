#include "SketchBindings.h"

#include <cmath>
#include <vector>

#include <glm/gtc/matrix_transform.hpp>

#include "ecs/MEcs.h"
#include "packs/rigComponent/src/CDrawStyle.h"
#include "packs/rigComponent/src/CTransform.h"
#include "packs/rigComponent/src/rig.h"
#include "packs/rigProject/src/rig/pages.h"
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
	bool hasFill = true;
	bool hasStroke = false;
	float fillR = 1.f, fillG = 1.f, fillB = 1.f, fillA = 1.f;
	float strokeR = 0.f, strokeG = 0.f, strokeB = 0.f, strokeA = 1.f;
	float strokeWidth = 1.f;
	float fillOpacity = 1.f;
	glm::mat4 model{1.f};
	std::vector<glm::mat4> matrixStack;
	std::vector<glm::vec2> path;
	bool pathClosed = false;
};



Runtime* g_rt = nullptr;

void resetStyle() {
	if (!g_rt) {
		return;
	}
	g_rt->hasFill = true;
	g_rt->hasStroke = false;
	g_rt->fillR = g_rt->fillG = g_rt->fillB = g_rt->fillA = 1.f;
	g_rt->strokeR = g_rt->strokeG = g_rt->strokeB = 0.f;
	g_rt->strokeA = 1.f;
	g_rt->strokeWidth = 1.f;
	g_rt->fillOpacity = 1.f;
	g_rt->model = glm::mat4(1.f);
	g_rt->matrixStack.clear();
	g_rt->path.clear();
	g_rt->pathClosed = false;
}

void destroyTracked() {
	if (!g_rt || !g_rt->ecs) {
		resetStyle();
		return;
	}
	for (auto e : g_rt->entities) {
		if (g_rt->ecs->registry().valid(e)) {
			g_rt->ecs->destroyEntity(e);
		}
	}
	g_rt->entities.clear();
	rig::clearPages();
	resetStyle();
}

bool requireRt(const char* fn) {
	if (g_rt && g_rt->ecs) {
		return true;
	}
	PyErr_Format(PyExc_RuntimeError, "rig.%s: no ECS", fn);
	return false;
}

void track(entt::entity e) {
	if (e == entt::null) {
		return;
	}
	g_rt->entities.push_back(e);
	rig::placeOnPage(*g_rt->ecs, e);
}

glm::vec2 xfPoint(float x, float y) {
	const glm::vec4 p = g_rt->model * glm::vec4(x, y, 0.f, 1.f);
	return {p.x, p.y};
}

float linearSx() {
	return glm::length(glm::vec2(g_rt->model[0][0], g_rt->model[0][1]));
}

float linearSy() {
	return glm::length(glm::vec2(g_rt->model[1][0], g_rt->model[1][1]));
}

float linearRotZ() {
	return std::atan2(g_rt->model[0][1], g_rt->model[0][0]);
}

float avgScale() {
	return 0.5f * (linearSx() + linearSy());
}

float rotDegrees() {
	return linearRotZ() * (180.f / 3.14159265f);
}

void setRotZ(entt::entity e, float rad) {
	if (e == entt::null || std::fabs(rad) < 1e-6f) {
		return;
	}
	if (!g_rt->ecs->hasComponent<rigkit::ecs::CTransform>(e)) {
		return;
	}
	g_rt->ecs->getComponent<rigkit::ecs::CTransform>(e).setEulerRadians({0.f, 0.f, rad});
}

rigkit::ecs::CDrawStyle currentStyle() {
	rigkit::ecs::CDrawStyle s;
	s.hasFill = g_rt->hasFill;
	s.hasStroke = g_rt->hasStroke;
	s.setFillColor(g_rt->fillR, g_rt->fillG, g_rt->fillB, g_rt->fillA * g_rt->fillOpacity);
	s.setStrokeColor(g_rt->strokeR, g_rt->strokeG, g_rt->strokeB, g_rt->strokeA);
	s.strokeWidth = g_rt->strokeWidth;
	return s;
}

bool hasPaint() {
	return g_rt && (g_rt->hasFill || g_rt->hasStroke);
}

rigkit::ecs::CDrawStyle lineStyle() {
	if (g_rt->hasStroke) {
		return rig::stroke(g_rt->strokeR, g_rt->strokeG, g_rt->strokeB, g_rt->strokeA,
						   g_rt->strokeWidth);
	}
	return rig::stroke(g_rt->fillR, g_rt->fillG, g_rt->fillB, g_rt->fillA * g_rt->fillOpacity,
					   g_rt->strokeWidth);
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
		g_rt->hasFill = false;
	} else {
		g_rt->hasFill = true;
		g_rt->fillR = r;
		g_rt->fillG = g;
		g_rt->fillB = b;
		g_rt->fillA = a;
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
		g_rt->hasStroke = false;
	} else {
		g_rt->hasStroke = true;
		g_rt->strokeR = r;
		g_rt->strokeG = g;
		g_rt->strokeB = b;
		g_rt->strokeA = a;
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
	g_rt->strokeWidth = static_cast<float>(w);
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
	g_rt->fillOpacity = static_cast<float>(o);
	Py_RETURN_NONE;
}

PyObject* py_noFill(PyObject*, PyObject*) {
	if (!requireRt("noFill")) {
		return nullptr;
	}
	g_rt->hasFill = false;
	Py_RETURN_NONE;
}

PyObject* py_noStroke(PyObject*, PyObject*) {
	if (!requireRt("noStroke")) {
		return nullptr;
	}
	g_rt->hasStroke = false;
	Py_RETURN_NONE;
}

PyObject* py_pushMatrix(PyObject*, PyObject*) {
	if (!requireRt("pushMatrix")) {
		return nullptr;
	}
	g_rt->matrixStack.push_back(g_rt->model);
	Py_RETURN_NONE;
}

PyObject* py_popMatrix(PyObject*, PyObject*) {
	if (!requireRt("popMatrix")) {
		return nullptr;
	}
	if (!g_rt->matrixStack.empty()) {
		g_rt->model = g_rt->matrixStack.back();
		g_rt->matrixStack.pop_back();
	}
	Py_RETURN_NONE;
}

PyObject* py_resetMatrix(PyObject*, PyObject*) {
	if (!requireRt("resetMatrix")) {
		return nullptr;
	}
	g_rt->model = glm::mat4(1.f);
	g_rt->matrixStack.clear();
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
	g_rt->model =
		glm::translate(g_rt->model, glm::vec3(static_cast<float>(x), static_cast<float>(y), 0.f));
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
	g_rt->model = glm::rotate(g_rt->model, static_cast<float>(angle), glm::vec3(0.f, 0.f, 1.f));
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
		sy = sx;
	} else if (!PyArg_ParseTuple(args, "dd", &sx, &sy)) {
		return nullptr;
	}
	g_rt->model =
		glm::scale(g_rt->model, glm::vec3(static_cast<float>(sx), static_cast<float>(sy), 1.f));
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
	if (!hasPaint()) {
		Py_RETURN_NONE;
	}
	const auto p = xfPoint(static_cast<float>(x), static_cast<float>(y));
	const float sx = linearSx();
	const float sy = linearSy();
	if (std::fabs(sx - sy) < 1e-4f) {
		track(rig::makeCircle(p.x, p.y, static_cast<float>(r) * sx, currentStyle()));
	} else {
		auto e = rig::makeEllipse(p.x, p.y, static_cast<float>(r) * 2.f * sx,
								  static_cast<float>(r) * 2.f * sy, currentStyle());
		setRotZ(e, linearRotZ());
		track(e);
	}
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
	if (!hasPaint()) {
		Py_RETURN_NONE;
	}
	const auto p = xfPoint(static_cast<float>(x), static_cast<float>(y));
	auto e = rig::makeRect(p.x, p.y, static_cast<float>(w) * linearSx(),
						   static_cast<float>(h) * linearSy(), currentStyle());
	setRotZ(e, linearRotZ());
	track(e);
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
	if (!hasPaint()) {
		Py_RETURN_NONE;
	}
	const auto p = xfPoint(static_cast<float>(x), static_cast<float>(y));
	auto e = rig::makeEllipse(p.x, p.y, static_cast<float>(w) * linearSx(),
							  static_cast<float>(h) * linearSy(), currentStyle());
	setRotZ(e, linearRotZ());
	track(e);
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
	if (!hasPaint()) {
		Py_RETURN_NONE;
	}
	const float cx = static_cast<float>(x + w * 0.5);
	const float cy = static_cast<float>(y + h * 0.5);
	const auto p = xfPoint(cx, cy);
	auto e = rig::makeEllipse(p.x, p.y, static_cast<float>(w) * linearSx(),
							  static_cast<float>(h) * linearSy(), currentStyle());
	setRotZ(e, linearRotZ());
	track(e);
	Py_RETURN_NONE;
}

bool parsePoint(PyObject* obj, double* x, double* y) {
	return PyArg_ParseTuple(obj, "dd", x, y) != 0;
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
	if (!g_rt->hasStroke && !g_rt->hasFill) {
		Py_RETURN_NONE;
	}
	const auto a = xfPoint(static_cast<float>(x1), static_cast<float>(y1));
	const auto b = xfPoint(static_cast<float>(x2), static_cast<float>(y2));
	track(rig::makeLine(a.x, a.y, b.x, b.y, lineStyle()));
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
	if (!hasPaint()) {
		Py_RETURN_NONE;
	}
	std::vector<glm::vec2> pts = {xfPoint(static_cast<float>(x1), static_cast<float>(y1)),
								  xfPoint(static_cast<float>(x2), static_cast<float>(y2)),
								  xfPoint(static_cast<float>(x3), static_cast<float>(y3))};
	track(rig::makePolygon(std::move(pts), true, currentStyle()));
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
		pts.push_back(xfPoint(static_cast<float>(x), static_cast<float>(y)));
	}
	if (!hasPaint()) {
		Py_RETURN_NONE;
	}
	track(rig::makePolygon(std::move(pts), true, currentStyle()));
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
	if (!hasPaint()) {
		Py_RETURN_NONE;
	}
	const auto p = xfPoint(static_cast<float>(x), static_cast<float>(y));
	track(rig::makeRegularPolygon(p.x, p.y, static_cast<float>(r) * avgScale(),
								  static_cast<int>(sides), static_cast<float>(rot) + rotDegrees(),
								  currentStyle()));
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
	if (!hasPaint()) {
		Py_RETURN_NONE;
	}
	const auto p = xfPoint(static_cast<float>(x), static_cast<float>(y));
	const float s = avgScale();
	track(rig::makeStar(p.x, p.y, static_cast<float>(r) * s, static_cast<float>(inner) * s,
						static_cast<int>(points), static_cast<float>(rot) + rotDegrees(),
						currentStyle()));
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
	if (!hasPaint()) {
		Py_RETURN_NONE;
	}
	const auto p = xfPoint(static_cast<float>(x), static_cast<float>(y));
	const float d = rotDegrees();
	track(rig::makeArc(p.x, p.y, static_cast<float>(r) * avgScale(), static_cast<float>(start) + d,
					   static_cast<float>(end) + d, pie != 0, currentStyle()));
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
	if (!hasPaint()) {
		Py_RETURN_NONE;
	}
	const auto p = xfPoint(static_cast<float>(x), static_cast<float>(y));
	const float s = avgScale();
	track(rig::makeRing(p.x, p.y, static_cast<float>(outer) * s, static_cast<float>(inner) * s,
						currentStyle()));
	Py_RETURN_NONE;
}

PyObject* py_beginPath(PyObject*, PyObject*) {
	if (!requireRt("beginPath")) {
		return nullptr;
	}
	g_rt->path.clear();
	g_rt->pathClosed = false;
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
	g_rt->path.push_back({static_cast<float>(x), static_cast<float>(y)});
	g_rt->pathClosed = false;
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
	g_rt->path.push_back({static_cast<float>(x), static_cast<float>(y)});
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
	(void)x1;
	(void)y1;
	(void)x2;
	(void)y2;
	g_rt->path.push_back({static_cast<float>(x3), static_cast<float>(y3)});
	Py_RETURN_NONE;
}

PyObject* py_closePath(PyObject*, PyObject*) {
	if (!requireRt("closePath")) {
		return nullptr;
	}
	g_rt->pathClosed = true;
	Py_RETURN_NONE;
}

PyObject* py_drawPath(PyObject*, PyObject*) {
	if (!requireRt("drawPath")) {
		return nullptr;
	}
	if (g_rt->path.size() < 2 || !hasPaint()) {
		Py_RETURN_NONE;
	}
	std::vector<glm::vec2> pts;
	pts.reserve(g_rt->path.size());
	for (const auto& p : g_rt->path) {
		pts.push_back(xfPoint(p.x, p.y));
	}
	if (pts.size() == 2) {
		track(rig::makeLine(pts[0].x, pts[0].y, pts[1].x, pts[1].y, lineStyle()));
	} else {
		const bool closed = g_rt->pathClosed || g_rt->hasFill;
		track(rig::makePolygon(std::move(pts), closed, currentStyle()));
	}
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
	rig::makePage(*g_rt->ecs, static_cast<float>(w), static_cast<float>(h), unit);
	g_rt->model = glm::mat4(1.f);
	g_rt->matrixStack.clear();
	Py_RETURN_NONE;
}

PyObject* py_clear(PyObject*, PyObject*) {
	destroyTracked();
	Py_RETURN_NONE;
}

PyMethodDef kMethods[] = {
	{"fill", py_fill, METH_VARARGS, "fill(None|gray|r,g,b[,a])"},
	{"stroke", py_stroke, METH_VARARGS, "stroke(None|gray|r,g,b[,a])"},
	{"strokeWidth", py_strokeWidth, METH_VARARGS, "strokeWidth(w)"},
	{"fillOpacity", py_fillOpacity, METH_VARARGS, "fillOpacity(a) — scales fill alpha"},
	{"noFill", py_noFill, METH_NOARGS, "noFill()"},
	{"noStroke", py_noStroke, METH_NOARGS, "noStroke()"},
	{"pushMatrix", py_pushMatrix, METH_NOARGS, "pushMatrix()"},
	{"popMatrix", py_popMatrix, METH_NOARGS, "popMatrix()"},
	{"save", py_pushMatrix, METH_NOARGS, "save() — same as pushMatrix"},
	{"restore", py_popMatrix, METH_NOARGS, "restore() — same as popMatrix"},
	{"resetMatrix", py_resetMatrix, METH_NOARGS, "resetMatrix()"},
	{"translate", py_translate, METH_VARARGS, "translate(x, y)"},
	{"rotate", py_rotate, METH_VARARGS, "rotate(radians) — Graphics / glm"},
	{"scale", py_scale, METH_VARARGS, "scale(s) or scale(sx, sy)"},
	{"circle", py_circle, METH_VARARGS, "circle(x, y, r) — centre"},
	{"rect", py_rect, METH_VARARGS, "rect(x, y, w, h) — top-left"},
	{"ellipse", py_ellipse, METH_VARARGS, "ellipse(x, y, w, h) — centre"},
	{"oval", py_oval, METH_VARARGS, "oval(x, y, w, h) — top-left ellipse"},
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
	{"curveTo", py_curveTo, METH_VARARGS, "curveTo(c1x,c1y,c2x,c2y,x,y) — end point only"},
	{"closePath", py_closePath, METH_NOARGS, "closePath()"},
	{"drawPath", py_drawPath, METH_NOARGS, "drawPath() — paint current path"},
	{"page", py_page, METH_VARARGS, "page() or page(w, h[, unit]) — rig::makePage"},
	{"clear", py_clear, METH_NOARGS, "clear() — destroy sketch entities"},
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
	static Runtime rt;
	rt.ecs = ecs;
	g_rt = &rt;
	resetStyle();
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
