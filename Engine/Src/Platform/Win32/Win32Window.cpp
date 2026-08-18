#include "Win32Window.h"

#include "WireFrame/Core/Log.h"
#include "WireFrame/Core/Input.h"

#include <Windowsx.h>

// Forward-declared (global namespace, matching the real declaration in imgui_impl_win32.h)
// instead of including that header, so the generic platform layer doesn't hard-depend on
// ImGui; the signature/linkage matches exactly so this links against the real definition
// once the ImGui Win32 backend is initialized.
extern LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

namespace WireFrame {

static bool s_ImGuiHandlerEnabled = false;
static const wchar_t* kWindowClassName = L"WireFrameWindowClass";

void Window_SetImGuiHandlerEnabled(bool enabled) {
    s_ImGuiHandlerEnabled = enabled;
}

Win32Window::Win32Window(const WindowProps& props)
    : m_Width(props.width), m_Height(props.height) {
    HINSTANCE hInstance = GetModuleHandle(nullptr);

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(WNDCLASSEXW);
    wc.style = CS_HREDRAW | CS_VREDRAW | CS_OWNDC;
    wc.lpfnWndProc = &Win32Window::WndProc;
    wc.hInstance = hInstance;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.lpszClassName = kWindowClassName;
    RegisterClassExW(&wc);

    RECT rect{ 0, 0, static_cast<LONG>(m_Width), static_cast<LONG>(m_Height) };
    AdjustWindowRect(&rect, WS_OVERLAPPEDWINDOW, FALSE);

    std::wstring wideTitle(props.title.begin(), props.title.end());

    m_Hwnd = CreateWindowExW(
        0, kWindowClassName, wideTitle.c_str(), WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT, CW_USEDEFAULT, rect.right - rect.left, rect.bottom - rect.top,
        nullptr, nullptr, hInstance, this);

    SetWindowLongPtrW(m_Hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(this));

    ShowWindow(m_Hwnd, SW_SHOW);
    UpdateWindow(m_Hwnd);

    WF_CORE_INFO("Win32 window created ({0}x{1})", m_Width, m_Height);
}

Win32Window::~Win32Window() {
    if (m_Hwnd) {
        DestroyWindow(m_Hwnd);
        m_Hwnd = nullptr;
    }
    UnregisterClassW(kWindowClassName, GetModuleHandle(nullptr));
}

void Win32Window::PumpMessages() {
    MSG msg{};
    while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
}

LRESULT CALLBACK Win32Window::WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    Win32Window* window = reinterpret_cast<Win32Window*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));

    if (s_ImGuiHandlerEnabled) {
        if (ImGui_ImplWin32_WndProcHandler(hwnd, msg, wParam, lParam)) {
            return true;
        }
    }

    if (window) {
        return window->HandleMessage(msg, wParam, lParam);
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

LRESULT Win32Window::HandleMessage(UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_CLOSE: {
            m_ShouldClose = true;
            if (m_CloseCallback) m_CloseCallback();
            return 0;
        }
        case WM_DESTROY: {
            PostQuitMessage(0);
            return 0;
        }
        case WM_SIZE: {
            uint32_t width = LOWORD(lParam);
            uint32_t height = HIWORD(lParam);
            if (width > 0 && height > 0 && (width != m_Width || height != m_Height)) {
                m_Width = width;
                m_Height = height;
                if (m_ResizeCallback) m_ResizeCallback(m_Width, m_Height);
            }
            return 0;
        }
        case WM_KEYDOWN:
        case WM_SYSKEYDOWN: {
            Input::SetKeyState(static_cast<KeyCode>(wParam), true);
            return 0;
        }
        case WM_KEYUP:
        case WM_SYSKEYUP: {
            Input::SetKeyState(static_cast<KeyCode>(wParam), false);
            return 0;
        }
        case WM_LBUTTONDOWN: Input::SetMouseButtonState(0, true); return 0;
        case WM_LBUTTONUP:   Input::SetMouseButtonState(0, false); return 0;
        case WM_RBUTTONDOWN: Input::SetMouseButtonState(1, true); return 0;
        case WM_RBUTTONUP:   Input::SetMouseButtonState(1, false); return 0;
        case WM_MBUTTONDOWN: Input::SetMouseButtonState(2, true); return 0;
        case WM_MBUTTONUP:   Input::SetMouseButtonState(2, false); return 0;
        case WM_MOUSEMOVE: {
            Input::SetMousePosition(static_cast<float>(GET_X_LPARAM(lParam)), static_cast<float>(GET_Y_LPARAM(lParam)));
            return 0;
        }
        case WM_MOUSEWHEEL: {
            Input::AddScrollDelta(static_cast<float>(GET_WHEEL_DELTA_WPARAM(wParam)) / WHEEL_DELTA);
            return 0;
        }
        default:
            break;
    }
    return DefWindowProcW(m_Hwnd, msg, wParam, lParam);
}

Scope<Window> Window::Create(const WindowProps& props) {
    return MakeScope<Win32Window>(props);
}

} // namespace WireFrame
