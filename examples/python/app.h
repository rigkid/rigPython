#pragma once

#include <memory>
#include <string>

#include "core/IApp.h"
#include "core/util/CommandLineArgs.h"

namespace rigkit {
class rigPython;
}

class PythonApp : public rigkit::IApp {
  public:
	PythonApp();

	void parseCommandLineArgs(const rigkit::CommandLineArgs& args) override;
	void setup() override;
	void update(float dt) override;
	void draw() override {}

	bool smokeFailed() const { return m_smoke && !m_smokeOk; }

	void addCanvasScroll(float x, float y);
	bool reloadSketch();
	bool available() const;
	int shapeCount() const;
	const std::string& lastStdout() const { return m_stdout; }
	const std::string& lastError() const { return m_error; }

  private:
	void bootstrapPacks();
	void setupUi();
	void pollPageNav();
	void installCanvasScroll();
	bool installBindings();
	bool seedSketch();
	std::string sketchText() const;
	bool runSmoke();
	void maybeScreenshot(float dt);

	bool m_smoke = false;
	bool m_smokeOk = false;
	bool m_screenshot = false;
	bool m_screenshotRequested = false;
	float m_screenshotWait = 0.f;
	std::string m_screenshotPath;
	std::shared_ptr<rigkit::rigPython> m_py;
	std::string m_sketchPath;
	std::string m_stdout;
	std::string m_error;
	float m_wheelX = 0.f;
	float m_wheelY = 0.f;
};
