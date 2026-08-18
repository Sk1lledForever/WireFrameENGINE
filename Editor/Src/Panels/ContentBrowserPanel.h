#pragma once

#include <filesystem>

// Docked panel browsing the project's Assets directory (next to the editor executable).
class ContentBrowserPanel {
public:
    ContentBrowserPanel();
    void OnImGuiRender();

private:
    std::filesystem::path m_BaseDirectory;
    std::filesystem::path m_CurrentDirectory;
};
