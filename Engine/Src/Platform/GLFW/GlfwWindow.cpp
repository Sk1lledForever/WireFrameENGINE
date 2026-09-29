#include "Platform/GLFW/GlfwWindow.h"

#include "WireFrame/Core/Log.h"
#include "WireFrame/Core/Input.h"

#include <GLFW/glfw3.h>

#include <stdexcept>

namespace WireFrame {

namespace {
uint32_t s_WindowCount = 0;

void GlfwErrorCallback(int error, const char* description) {
    WF_CORE_ERROR("GLFW error ({0}): {1}", error, description);
}
}

GlfwWindow::GlfwWindow(const WindowProps& props) {
    if (s_WindowCount == 0) {
        glfwSetErrorCallback(GlfwErrorCallback);
        if (!glfwInit()) {
            WF_CORE_CRITICAL("glfwInit failed");
            throw std::runtime_error("Failed to initialize GLFW");
        }
    }

    // Both render backends manage their own swapchain - GLFW must not create a GL context.
    glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
    glfwWindowHint(GLFW_RESIZABLE, GLFW_TRUE);

    m_Window = glfwCreateWindow(static_cast<int>(props.width), static_cast<int>(props.height),
                                props.title.c_str(), nullptr, nullptr);
    if (!m_Window) {
        WF_CORE_CRITICAL("glfwCreateWindow failed");
        throw std::runtime_error("Failed to create GLFW window");
    }
    ++s_WindowCount;

    int fbWidth = 0, fbHeight = 0;
    glfwGetFramebufferSize(m_Window, &fbWidth, &fbHeight);
    m_Width = static_cast<uint32_t>(fbWidth);
    m_Height = static_cast<uint32_t>(fbHeight);

    glfwSetWindowUserPointer(m_Window, this);

    // These are installed before the ImGui GLFW backend initializes, which chains to them
    // (ImGui_ImplGlfw_Init with install_callbacks = true), so both ImGui and Input see every event.
    glfwSetFramebufferSizeCallback(m_Window, [](GLFWwindow* window, int width, int height) {
        GlfwWindow* self = FromHandle(window);
        // Minimized windows report 0x0 - keep the last valid size rather than resizing to nothing.
        if (width <= 0 || height <= 0) return;
        uint32_t w = static_cast<uint32_t>(width), h = static_cast<uint32_t>(height);
        if (w == self->m_Width && h == self->m_Height) return;
        self->m_Width = w;
        self->m_Height = h;
        if (self->m_ResizeCallback) self->m_ResizeCallback(w, h);
    });
    glfwSetWindowCloseCallback(m_Window, [](GLFWwindow* window) {
        GlfwWindow* self = FromHandle(window);
        if (self->m_CloseCallback) self->m_CloseCallback();
    });
    glfwSetKeyCallback(m_Window, [](GLFWwindow*, int key, int /*scancode*/, int action, int /*mods*/) {
        if (action == GLFW_PRESS) Input::SetKeyState(key, true);
        else if (action == GLFW_RELEASE) Input::SetKeyState(key, false);
    });
    glfwSetMouseButtonCallback(m_Window, [](GLFWwindow*, int button, int action, int /*mods*/) {
        Input::SetMouseButtonState(button, action == GLFW_PRESS);
    });
    glfwSetCursorPosCallback(m_Window, [](GLFWwindow*, double x, double y) {
        Input::SetMousePosition(static_cast<float>(x), static_cast<float>(y));
    });
    glfwSetScrollCallback(m_Window, [](GLFWwindow*, double /*xOffset*/, double yOffset) {
        Input::AddScrollDelta(static_cast<float>(yOffset));
    });

    WF_CORE_INFO("GLFW window created ({0}x{1} framebuffer)", m_Width, m_Height);
}

GlfwWindow::~GlfwWindow() {
    if (m_Window) {
        glfwDestroyWindow(m_Window);
        m_Window = nullptr;
        if (--s_WindowCount == 0) {
            glfwTerminate();
        }
    }
}

void GlfwWindow::PumpMessages() {
    glfwPollEvents();
}

bool GlfwWindow::ShouldClose() const {
    return glfwWindowShouldClose(m_Window) != 0;
}

GlfwWindow* GlfwWindow::FromHandle(GLFWwindow* window) {
    return static_cast<GlfwWindow*>(glfwGetWindowUserPointer(window));
}

Scope<Window> Window::Create(const WindowProps& props) {
    return MakeScope<GlfwWindow>(props);
}

} // namespace WireFrame
