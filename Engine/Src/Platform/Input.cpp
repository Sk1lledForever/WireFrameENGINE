#include "WireFrame/Core/Input.h"

#include <array>

namespace WireFrame {

namespace {
    std::array<bool, 512> s_Keys{}; // GLFW_KEY_LAST is 348
    std::array<bool, 8> s_MouseButtons{};
    float s_MouseX = 0.0f;
    float s_MouseY = 0.0f;
    float s_ScrollDelta = 0.0f;
}

bool Input::IsKeyPressed(KeyCode key) {
    if (key < 0 || key >= static_cast<KeyCode>(s_Keys.size())) return false;
    return s_Keys[key];
}

bool Input::IsMouseButtonPressed(MouseCode button) {
    if (button < 0 || button >= static_cast<MouseCode>(s_MouseButtons.size())) return false;
    return s_MouseButtons[button];
}

void Input::GetMousePosition(float& outX, float& outY) {
    outX = s_MouseX;
    outY = s_MouseY;
}

void Input::SetKeyState(KeyCode key, bool down) {
    if (key >= 0 && key < static_cast<KeyCode>(s_Keys.size())) s_Keys[key] = down;
}

void Input::SetMouseButtonState(MouseCode button, bool down) {
    if (button >= 0 && button < static_cast<MouseCode>(s_MouseButtons.size())) s_MouseButtons[button] = down;
}

void Input::SetMousePosition(float x, float y) {
    s_MouseX = x;
    s_MouseY = y;
}

void Input::AddScrollDelta(float delta) {
    s_ScrollDelta += delta;
}

float Input::ConsumeScrollDelta() {
    float delta = s_ScrollDelta;
    s_ScrollDelta = 0.0f;
    return delta;
}

} // namespace WireFrame
