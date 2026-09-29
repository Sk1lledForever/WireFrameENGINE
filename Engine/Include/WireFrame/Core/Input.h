#pragma once

#include "WireFrame/Core/Base.h"
#include <cstdint>

namespace WireFrame {

// Key codes are GLFW key codes (GLFW_KEY_*) - GLFW already translates each OS's native codes,
// so they're identical on every platform. Mouse buttons: 0 = left, 1 = right, 2 = middle.
using KeyCode = int32_t;
using MouseCode = int32_t;

class WF_API Input {
public:
    static bool IsKeyPressed(KeyCode key);
    static bool IsMouseButtonPressed(MouseCode button);
    static void GetMousePosition(float& outX, float& outY);

    // Returns the accumulated mouse-wheel delta since the last call and resets it to zero -
    // meant to be polled once per frame (e.g. by a camera controller).
    static float ConsumeScrollDelta();

    // Called by the window's event callbacks; not for game/editor code to call.
    static void SetKeyState(KeyCode key, bool down);
    static void SetMouseButtonState(MouseCode button, bool down);
    static void SetMousePosition(float x, float y);
    static void AddScrollDelta(float delta);
};

} // namespace WireFrame
