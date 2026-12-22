#include "app.h"

#include "rendering/U_gladGlfw.h"
#include "SketchBindings.h"
#include "SketchWindow.h"
#include "core/RigKitEngine.h"
#include "core/pack/MPack.h"
#include "core/util/AppPaths.h"
#include "imgui_internal.h"
#include "packs/rigCodeEditor/src/rigCodeEditor.h"
#include "packs/rigComponent/src/CAssetRef.h"
#include "packs/rigComponent/src/CCode.h"
#include "packs/rigComponent/src/rigComponent.h"
#include "packs/rigDocumentShell/src/PagesWindow.h"
#include "packs/rigImGui/src/MWindow.h"
#include "packs/rigImGui/src/Mui.h"
#include "packs/rigImGui/src/rigImGui.h"
#include "packs/rigProject/src/rig/pages.h"
#include "packs/rigProject/src/rigProject.h"
#include "packs/rigPython/src/PythonHost.h"
#include "packs/rigPython/src/rigPython.h"
#include "packs/rigSystems/src/rigSystems.h"

#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <spdlog/spdlog.h>
#include <sstream>

namespace {
constexpr const char* kSketchEntity = "sketch.py";

PythonApp* gNav = nullptr;
GLFWscrollfun gPrevScroll = nullptr;

void canvasScroll(GLFWwindow* w, double x, double y) {
	if (gPrevScroll) {
		gPrevScroll(w, x, y);
	}
	if (gNav) {
		gNav->addCanvasScroll(static_cast<float>(x), static_cast<float>(y));
	}
}
} // namespace

PythonApp::PythonApp() {
	window().width = 1100;
	window().height = 720;
	window().title = "rigPython - python";
	settings().appName = "python";
}

void PythonApp::parseCommandLineArgs(const rigkit::CommandLineArgs& args) {
	IApp::parseCommandLineArgs(args);
	if (args.hasFlag("smoke")) {
		m_smoke = true;
	}
	if (auto path = args.getValue("screenshot")) {
		m_screenshot = true;
		m_screenshotPath = *path;
	} else if (args.hasFlag("screenshot")) {
		m_screenshot = true;
	}
	if (args.hasFlag("help") || args.hasFlag("h")) {
		std::cout << "python - rigPython sketch runner\n\n"
				  << "  --smoke                 Run data/sketch.py, require shapes, exit\n"
				  << "  --screenshot[=PATH]     Capture framebuffer PNG and exit\n"
				  << "  --help\n";
		std::exit(0);
	}
}

void PythonApp::bootstrapPacks() {
	auto* packs = m_engine->getPackManager();
	if (!packs) {
		return;
	}
	packs->registerPack<rigkit::rigComponent>();
	packs->registerPack<rigkit::rigSystems>();
	packs->registerPack<rigkit::rigProject>();
	m_py = std::make_shared<rigkit::rigPython>();
	packs->registerPack(m_py);
	if (!m_engine->isHeadless()) {
		packs->registerPack<rigkit::rigImGui>();
		rigkit::rigCodeEditor::Options opts;
		opts.registerWindow = true;
		opts.windowVisible = true;
		opts.fontSize = 14.f;
		packs->registerPack(std::make_shared<rigkit::rigCodeEditor>(opts));
	}
	packs->initAll();
	packs->setupAll();
}

bool PythonApp::installBindings() {
	if (!m_py) {
		m_error = "rigPython not registered";
		return false;
	}
	m_py->addLibPath(rigkit::appPaths::getDataDir());
	std::string err;
	if (!sketch::install(*m_py, m_engine->getECSManager(), &err)) {
		m_error = err;
		return false;
	}
	return true;
}

bool PythonApp::seedSketch() {
	auto* ecs = m_engine ? m_engine->getECSManager() : nullptr;
	if (!ecs) {
		m_error = "no ECS";
		return false;
	}
	m_sketchPath = rigkit::appPaths::joinPath(rigkit::appPaths::getDataDir(), rigkit::python::kDefaultSketchName);
	std::ifstream in(m_sketchPath, std::ios::binary);
	if (!in) {
		m_error = "cannot open " + m_sketchPath;
		return false;
	}
	std::ostringstream ss;
	ss << in.rdbuf();
	const std::string text = ss.str();

	auto e = ecs->findEntity(kSketchEntity);
	if (e == entt::null) {
		e = ecs->createEntity(kSketchEntity);
		rigkit::ecs::CCode code;
		code.name = kSketchEntity;
		code.language = "python";
		code.text = text;
		ecs->addComponent<rigkit::ecs::CCode>(e, code);
		rigkit::ecs::CAssetRef ref;
		ref.kind = rigkit::ecs::CAssetRef::Kind::Other;
		ref.path = m_sketchPath;
		ecs->addComponent<rigkit::ecs::CAssetRef>(e, ref);
	} else {
		auto& code = ecs->getComponent<rigkit::ecs::CCode>(e);
		code.text = text;
		code.dirty = false;
		++code.epoch;
	}
	return true;
}

std::string PythonApp::sketchText() const {
	auto* ecs = m_engine ? m_engine->getECSManager() : nullptr;
	if (!ecs) {
		return {};
	}
	const auto e = ecs->findEntity(kSketchEntity);
	if (e == entt::null || !ecs->hasComponent<rigkit::ecs::CCode>(e)) {
		return {};
	}
	return ecs->getComponent<rigkit::ecs::CCode>(e).text;
}

bool PythonApp::reloadSketch() {
	m_error.clear();
	m_stdout.clear();
	sketch::clear();
	if (!m_py) {
		m_error = "rigPython not registered";
		return false;
	}
	const std::string text = sketchText();
	if (text.empty()) {
		m_error = "no CCode sketch buffer";
		return false;
	}
	if (!m_py->eval(text)) {
		m_error = m_py->lastError();
		m_stdout = m_py->lastStdout();
		return false;
	}
	m_stdout = m_py->lastStdout();
	return true;
}

bool PythonApp::available() const {
	return m_py && m_py->available();
}

int PythonApp::shapeCount() const {
	return sketch::shapeCount();
}

void PythonApp::pollPageNav() {
	if (!m_engine) {
		return;
	}
	rig::PageNavInput in;
	int designW = 0, designH = 0, fbW = 0, fbH = 0;
	m_engine->getPresentSize(designW, designH, fbW, fbH);
	const float sx = (fbW > 0) ? static_cast<float>(designW) / static_cast<float>(fbW) : 1.f;
	const float sy = (fbH > 0) ? static_cast<float>(designH) / static_cast<float>(fbH) : 1.f;
	float vx = 0.f, vy = 0.f, vw = 0.f, vh = 0.f;
	if (auto* ui = m_engine->getUiManager(); ui && ui->centralViewRect(vx, vy, vw, vh)) {
		in.viewX = vx * sx;
		in.viewY = vy * sy;
		in.viewW = vw * sx;
		in.viewH = vh * sy;
	} else if (designW > 0 && designH > 0) {
		in.viewW = static_cast<float>(designW);
		in.viewH = static_cast<float>(designH);
	}
	if (ImGui::GetCurrentContext()) {
		const ImGuiIO& io = ImGui::GetIO();
		const ImGuiViewport* vp = ImGui::GetMainViewport();
		const float ox = vp ? vp->Pos.x : 0.f;
		const float oy = vp ? vp->Pos.y : 0.f;
		in.mouseX = (io.MousePos.x - ox) * sx;
		in.mouseY = (io.MousePos.y - oy) * sy;
		in.pan = io.MouseDown[0] || io.MouseDown[2];
		in.blocked = io.WantCaptureMouse;
	}
	in.wheel = m_wheelY;
	in.wheelH = m_wheelX;
	m_wheelX = 0.f;
	m_wheelY = 0.f;
	rig::pollPageNav(in);
}

void PythonApp::addCanvasScroll(float x, float y) {
	m_wheelX += x;
	m_wheelY += y;
}

void PythonApp::installCanvasScroll() {
	if (!m_engine || !m_engine->getWindow()) {
		return;
	}
	gNav = this;
	gPrevScroll = glfwSetScrollCallback(m_engine->getWindow(), canvasScroll);
}

bool PythonApp::runSmoke() {
	if (!available()) {
		spdlog::error("python - available()=false ({})", m_error.empty() ? "no embed" : m_error);
		return false;
	}
	if (!reloadSketch()) {
		spdlog::error("python - sketch failed: {}", m_error);
		return false;
	}
	if (shapeCount() <= 0) {
		m_error = "sketch spawned no shapes";
		spdlog::error("python - {}", m_error);
		return false;
	}
	spdlog::info("python - smoke ok shapes={} stdout={}", shapeCount(), m_stdout);
	return true;
}

void PythonApp::setupUi() {
	auto* ui = m_engine->getUiManager();
	auto* mui = dynamic_cast<rigkit::Mui*>(ui);
	if (!mui || !mui->getWindowManager()) {
		spdlog::warn("python - no IMui");
		return;
	}
	if (mui) {
		mui->setDockPassthroughCentral(true);
		mui->setDockLayoutBuilder([mui](ImGuiID dockspaceId) {
			ImGuiDockNode* node = ImGui::DockBuilderGetNode(dockspaceId);
			if (!node) {
				return;
			}
			if (node->IsSplitNode()) {
				mui->setDockLayoutBuilder(nullptr);
				return;
			}
			const ImGuiViewport* vp = ImGui::GetMainViewport();
			ImGui::DockBuilderRemoveNode(dockspaceId);
			ImGui::DockBuilderAddNode(dockspaceId, ImGuiDockNodeFlags_DockSpace);
			ImGui::DockBuilderSetNodeSize(dockspaceId, vp->WorkSize);
			ImGuiID left = 0, rest = 0, leftBottom = 0, leftTop = 0;
			ImGui::DockBuilderSplitNode(dockspaceId, ImGuiDir_Left, 0.42f, &left, &rest);
			ImGui::DockBuilderSplitNode(left, ImGuiDir_Down, 0.28f, &leftBottom, &leftTop);
			ImGui::DockBuilderDockWindow("Code Editor", leftTop);
			ImGui::DockBuilderDockWindow("Sketch", leftBottom);
			ImGui::DockBuilderDockWindow("Pages", leftBottom);
			ImGui::DockBuilderFinish(dockspaceId);
			mui->setDockLayoutBuilder(nullptr);
		});
	}
	auto* wm = mui->getWindowManager();
	wm->createWindow<SketchWindow>(this);
	wm->createWindow<rigkit::PagesWindow>();
	wm->showWindow("Sketch");
	wm->showWindow("Pages");
}

void PythonApp::setup() {
	spdlog::info("python - sketch runner");
	m_engine->setClearColor(0.10f, 0.11f, 0.14f, 1.0f);

	bootstrapPacks();
	installCanvasScroll();
	if (!installBindings()) {
		spdlog::error("python - {}", m_error);
	}
	if (!seedSketch()) {
		spdlog::error("python - {}", m_error);
	}

	if (m_smoke) {
		m_smokeOk = runSmoke();
		if (auto* win = m_engine->getWindow()) {
			glfwSetWindowShouldClose(win, GLFW_TRUE);
		}
		return;
	}

	if (m_error.empty() && !reloadSketch()) {
		spdlog::error("python - {}", m_error);
	} else if (m_error.empty()) {
		spdlog::info("python - sketch ok shapes={} ({})", shapeCount(), m_stdout);
	}

	setupUi();
}

void PythonApp::maybeScreenshot(float dt) {
	if (!m_screenshot || !m_engine) {
		return;
	}
	m_screenshotWait += dt;
	if (!m_screenshotRequested && m_screenshotWait >= 1.0f) {
		if (auto* mui = dynamic_cast<rigkit::Mui*>(m_engine->getUiManager())) {
			mui->requestExportPng();
			m_screenshotRequested = true;
		} else {
			spdlog::error("screenshot: no Mui");
			m_screenshot = false;
		}
		return;
	}
	if (!m_screenshotRequested || m_screenshotWait < 1.15f) {
		return;
	}

	namespace fs = std::filesystem;
	const fs::path exportDir = fs::path(rigkit::appPaths::getDataDir()) / "export";
	fs::path newest;
	std::error_code ec;
	fs::file_time_type newestTime{};
	bool have = false;
	if (fs::exists(exportDir, ec)) {
		for (const auto& entry : fs::directory_iterator(exportDir, ec)) {
			if (!entry.is_regular_file(ec) || entry.path().extension() != ".png") {
				continue;
			}
			const auto t = entry.last_write_time(ec);
			if (!have || t > newestTime) {
				newest = entry.path();
				newestTime = t;
				have = true;
			}
		}
	}
	if (!have) {
		spdlog::error("screenshot: no PNG in {}", exportDir.string());
		m_screenshot = false;
		if (auto* win = m_engine->getWindow()) {
			glfwSetWindowShouldClose(win, GLFW_TRUE);
		}
		std::exit(1);
	}

	fs::path dest = m_screenshotPath.empty() ? newest : fs::path(m_screenshotPath);
	if (!m_screenshotPath.empty()) {
		fs::create_directories(dest.parent_path(), ec);
		fs::copy_file(newest, dest, fs::copy_options::overwrite_existing, ec);
		if (ec) {
			spdlog::error("screenshot: copy failed - {}", ec.message());
			m_screenshot = false;
			std::exit(1);
		}
	}
	spdlog::info("screenshot wrote {}", dest.string());
	m_screenshot = false;
	if (auto* win = m_engine->getWindow()) {
		glfwSetWindowShouldClose(win, GLFW_TRUE);
	}
}

void PythonApp::update(float dt) {
	pollPageNav();
	maybeScreenshot(dt);
}
