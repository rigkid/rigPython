#pragma once

#include "packs/rigImGui/src/IWindow.h"

class PythonApp;

class SketchWindow : public rigkit::IWindow {
  public:
	explicit SketchWindow(PythonApp* app);

  protected:
	void renderContents() override;

  private:
	PythonApp* m_app = nullptr;
};
