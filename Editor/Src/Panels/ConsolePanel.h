#pragma once

// Docked panel showing recent engine/app log output (backed by WireFrame::Log's ringbuffer sink).
class ConsolePanel {
public:
    void OnImGuiRender();
};
