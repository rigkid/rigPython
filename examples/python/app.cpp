#include "app.h"

#include "rendering/U_gladGlfw.h"
#include <spdlog/spdlog.h>
#include "core/RigKitEngine.h"
#include "core/pack/MPack.h"
#include "packs/rigPython/src/rigPython.h"

void PythonApp::parseCommandLineArgs(const rigkit::CommandLineArgs& args) {
	IApp::parseCommandLineArgs(args);
	if (args.hasFlag("smoke")) {
		m_smoke = true;
	}
}

void PythonApp::setup() {
	spdlog::info("python — CPython embed smoke");
	m_engine->setClearColor(0.12f, 0.14f, 0.18f, 1.0f);

	auto* packs = m_engine->getPackManager();
	if (!packs) {
		return;
	}
	auto py = std::make_shared<rigkit::rigPython>();
	packs->registerPack(py);
	packs->initAll();
	packs->setupAll();

	m_smokeOk = false;
	if (!py->available()) {
		spdlog::error("python — available()=false ({})", py->lastError());
	} else if (!py->eval("print('rigPython', 2 + 2)")) {
		spdlog::error("python — eval failed: {}", py->lastError());
	} else {
		m_smokeOk = true;
		spdlog::info("python — eval ok ({})", py->lastStdout());
	}

	if (m_smoke) {
		if (auto* win = m_engine->getWindow()) {
			glfwSetWindowShouldClose(win, GLFW_TRUE);
		}
	}
}
