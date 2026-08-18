#pragma once

#include "WireFrame/Core/Window.h"

#include <Windows.h>

namespace WireFrame {

// Called by IRenderDevice::InitImGuiBackend / ShutdownImGuiBackend so the window's WndProc
// forwards input messages to Dear ImGui once (and only once) an ImGui backend is live.
void Window_SetImGuiHandlerEnabled(bool enabled);

class Win32Window : public Window {
public:
    explicit Win32Window(const WindowProps& props);
    ~Win32Window() override;

    void PumpMessages() override;
    void* GetNativeHandle() const override { return m_Hwnd; }

    uint32_t GetWidth() const override { return m_Width; }
    uint32_t GetHeight() const override { return m_Height; }
    bool ShouldClose() const override { return m_ShouldClose; }

    void SetResizeCallback(WindowResizeCallback callback) override { m_ResizeCallback = std::move(callback); }
    void SetCloseCallback(WindowCloseCallback callback) override { m_CloseCallback = std::move(callback); }

private:
    static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);
    LRESULT HandleMessage(UINT msg, WPARAM wParam, LPARAM lParam);

    HWND m_Hwnd = nullptr;
    uint32_t m_Width = 0;
    uint32_t m_Height = 0;
    bool m_ShouldClose = false;

    WindowResizeCallback m_ResizeCallback;
    WindowCloseCallback m_CloseCallback;
};

} // namespace WireFrame
