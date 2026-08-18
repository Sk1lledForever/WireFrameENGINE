#pragma once

#include "WireFrame/Core/Base.h"
#include <cstdint>

namespace WireFrame {

// Key codes are Win32 virtual-key codes today (single supported platform). If/when a
// second platform lands this becomes a translated enum instead of a passthrough.
using KeyCode = int32_t;
using MouseCode = int32_t;

class WF_API Input {
public:
    static bool IsKeyPressed(KeyCode key);
    static bool IsMouseButtonPressed(MouseCode button);
    static void GetMousePosition(float& outX, float& outY);

    // Called by the Win32 window's message pump; not for game/editor code to call.
    static void SetKeyState(KeyCode key, bool down);
    static void SetMouseButtonState(MouseCode button, bool down);
    static void SetMousePosition(float x, float y);
};

} // namespace WireFrame
