#pragma once

#include "packs/rigImGui/src/ImGuiPanel.h"
class PythonApp;

class SketchWindow : public rigkit::ImGuiPanel {
  public:
	explicit SketchWindow(PythonApp* app);

  protected:
	void renderContents() override;

  private:
	PythonApp* m_app = nullptr;
};
