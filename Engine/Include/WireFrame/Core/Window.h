#pragma once

#include "WireFrame/Core/Base.h"

#include <cstdint>
#include <functional>
#include <string>

namespace WireFrame {

struct WindowProps {
    std::string title = "WireFrame";
    uint32_t width = 1600;
    uint32_t height = 900;
};

// Fired on resize (including live drag-resize) so the render device / editor viewport can react.
using WindowResizeCallback = std::function<void(uint32_t width, uint32_t height)>;
using WindowCloseCallback = std::function<void()>;

// Thin abstraction over a native OS window. Only a Win32 implementation exists today
// (Win32Window); the interface exists so a future Linux/macOS platform layer can plug in
// without touching Application or the RHI.
class WF_API Window {
public:
    virtual ~Window() = default;

    virtual void PumpMessages() = 0;
    virtual void* GetNativeHandle() const = 0;

    virtual uint32_t GetWidth() const = 0;
    virtual uint32_t GetHeight() const = 0;
    virtual bool ShouldClose() const = 0;

    virtual void SetResizeCallback(WindowResizeCallback callback) = 0;
    virtual void SetCloseCallback(WindowCloseCallback callback) = 0;

    static Scope<Window> Create(const WindowProps& props = WindowProps());
};

} // namespace WireFrame
