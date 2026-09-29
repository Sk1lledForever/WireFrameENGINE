#pragma once

#include "WireFrame/Core/Window.h"

struct GLFWwindow;

namespace WireFrame {

// GLFW-backed window, used on every platform (Win32, Cocoa, X11/Wayland). GetNativeHandle()
// returns the GLFWwindow*; backends that need the raw OS handle (D3D12 -> HWND) extract it
// themselves via glfwGetWin32Window.
class GlfwWindow : public Window {
public:
    explicit GlfwWindow(const WindowProps& props);
    ~GlfwWindow() override;

    void PumpMessages() override;
    void* GetNativeHandle() const override { return m_Window; }

    uint32_t GetWidth() const override { return m_Width; }
    uint32_t GetHeight() const override { return m_Height; }
    bool ShouldClose() const override;

    void SetResizeCallback(WindowResizeCallback callback) override { m_ResizeCallback = std::move(callback); }
    void SetCloseCallback(WindowCloseCallback callback) override { m_CloseCallback = std::move(callback); }

private:
    static GlfwWindow* FromHandle(GLFWwindow* window);

    GLFWwindow* m_Window = nullptr;
    // Framebuffer size in pixels (not window/screen coordinates): on Retina displays these differ,
    // and it's the pixel size the swapchain must match.
    uint32_t m_Width = 0;
    uint32_t m_Height = 0;

    WindowResizeCallback m_ResizeCallback;
    WindowCloseCallback m_CloseCallback;
};

} // namespace WireFrame
