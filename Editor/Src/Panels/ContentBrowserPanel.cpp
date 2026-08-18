#include "Panels/ContentBrowserPanel.h"

#include <imgui.h>
#include <Windows.h>

namespace {
std::filesystem::path GetExecutableDirectory() {
    wchar_t buffer[MAX_PATH];
    GetModuleFileNameW(nullptr, buffer, MAX_PATH);
    return std::filesystem::path(buffer).parent_path();
}
}

ContentBrowserPanel::ContentBrowserPanel() {
    m_BaseDirectory = GetExecutableDirectory() / "Assets";
    std::filesystem::create_directories(m_BaseDirectory);
    m_CurrentDirectory = m_BaseDirectory;
}

void ContentBrowserPanel::OnImGuiRender() {
    ImGui::Begin("Content Browser");

    if (m_CurrentDirectory != m_BaseDirectory) {
        if (ImGui::Button("<- Back")) {
            m_CurrentDirectory = m_CurrentDirectory.parent_path();
        }
    }

    static float padding = 16.0f, thumbnailSize = 64.0f;
    float cellSize = thumbnailSize + padding;
    float panelWidth = ImGui::GetContentRegionAvail().x;
    int columnCount = static_cast<int>(panelWidth / cellSize);
    if (columnCount < 1) columnCount = 1;

    ImGui::Columns(columnCount, nullptr, false);

    if (std::filesystem::exists(m_CurrentDirectory)) {
        for (auto& entry : std::filesystem::directory_iterator(m_CurrentDirectory)) {
            const auto& path = entry.path();
            std::string filename = path.filename().string();

            ImGui::PushID(filename.c_str());
            const char* label = entry.is_directory() ? "[Dir]" : "[File]";
            if (ImGui::Button(label, ImVec2(thumbnailSize, thumbnailSize))) {
                if (entry.is_directory()) {
                    m_CurrentDirectory /= path.filename();
                }
            }
            ImGui::TextWrapped("%s", filename.c_str());
            ImGui::NextColumn();
            ImGui::PopID();
        }
    }

    ImGui::Columns(1);
    ImGui::End();
}
