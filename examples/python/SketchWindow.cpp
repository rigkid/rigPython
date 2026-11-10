#include "SketchWindow.h"

#include <imgui.h>
#include "app.h"

SketchWindow::SketchWindow(PythonApp* app) : rigkit::ImGuiPanel("Sketch", 0), m_app(app) {}

void SketchWindow::renderContents() {
	if (!m_app) {
		return;
	}

	ImGui::TextUnformatted("rigPython - run sketch");
	ImGui::Separator();

	if (m_app->available()) {
		ImGui::TextColored(ImVec4(0.45f, 0.85f, 0.55f, 1.f), "CPython embed ready");
	} else {
		ImGui::TextColored(ImVec4(1.f, 0.45f, 0.35f, 1.f), "CPython not available");
	}
	ImGui::Text("Shapes: %d", m_app->shapeCount());
	ImGui::TextUnformatted("Edit in Code Editor, then Reload. Pages window for view.");

	if (ImGui::Button("Reload") && m_app->available()) {
		m_app->reloadSketch();
	}

	if (!m_app->lastError().empty()) {
		ImGui::Separator();
		ImGui::TextColored(ImVec4(1.f, 0.4f, 0.3f, 1.f), "%s", m_app->lastError().c_str());
	}

	ImGui::Separator();
	ImGui::TextUnformatted("Stdout");
	if (ImGui::BeginChild("stdout", ImVec2(0, 0), ImGuiChildFlags_Borders)) {
		ImGui::TextUnformatted(m_app->lastStdout().empty() ? "(empty)"
														   : m_app->lastStdout().c_str());
	}
	ImGui::EndChild();
}
