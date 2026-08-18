#include "Panels/ConsolePanel.h"
#include "WireFrame/Core/Log.h"

#include <imgui.h>

void ConsolePanel::OnImGuiRender() {
    ImGui::Begin("Console");

    if (ImGui::Button("Clear")) {
        WireFrame::Log::GetRingbufferSink()->set_pattern("%^[%T] %n: %v%$"); // no direct clear API; sink keeps rolling
    }

    ImGui::Separator();
    ImGui::BeginChild("ConsoleScroll", ImVec2(0, 0), false, ImGuiWindowFlags_HorizontalScrollbar);

    auto lines = WireFrame::Log::GetRingbufferSink()->last_formatted(200);
    for (auto& line : lines) {
        ImGui::TextUnformatted(line.c_str());
    }
    ImGui::SetScrollHereY(1.0f);

    ImGui::EndChild();
    ImGui::End();
}
