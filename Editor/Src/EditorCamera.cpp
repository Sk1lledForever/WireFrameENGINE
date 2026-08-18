#include "EditorCamera.h"
#include "WireFrame/Core/Input.h"

#define GLM_ENABLE_EXPERIMENTAL
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtx/quaternion.hpp>
#include <algorithm>

using namespace WireFrame;

namespace {
    constexpr float kOrbitSensitivity = 0.005f;
    constexpr float kZoomSpeed = 0.5f;
    constexpr float kMinDistance = 0.5f;
}

void EditorCamera::SetViewportSize(float width, float height) {
    if (height <= 0.0f) return;
    m_AspectRatio = width / height;
}

namespace {
glm::quat GetOrientationImpl(float pitch, float yaw) {
    return glm::quat(glm::vec3(-pitch, -yaw, 0.0f));
}
}

void EditorCamera::OnUpdate(float /*deltaTime*/, bool viewportFocused) {
    float mouseX, mouseY;
    Input::GetMousePosition(mouseX, mouseY);
    glm::vec2 mousePos{ mouseX, mouseY };

    if (!m_HasLastMousePos) {
        m_LastMousePos = mousePos;
        m_HasLastMousePos = true;
    }
    glm::vec2 delta = mousePos - m_LastMousePos;
    m_LastMousePos = mousePos;

    if (viewportFocused) {
        if (Input::IsMouseButtonPressed(1 /* right mouse button */)) {
            m_Yaw -= delta.x * kOrbitSensitivity;
            m_Pitch -= delta.y * kOrbitSensitivity;
            m_Pitch = std::clamp(m_Pitch, -1.5f, 1.5f); // avoid gimbal flip at the poles
        }

        float scroll = Input::ConsumeScrollDelta();
        m_Distance = std::max(kMinDistance, m_Distance - scroll * kZoomSpeed);
    } else {
        Input::ConsumeScrollDelta(); // don't let scroll accumulate while not focused
    }
}

glm::vec3 EditorCamera::CalculatePosition() const {
    glm::quat orientation = GetOrientationImpl(m_Pitch, m_Yaw);
    glm::vec3 forward = glm::rotate(orientation, glm::vec3(0.0f, 0.0f, -1.0f));
    return m_FocalPoint - forward * m_Distance;
}

glm::mat4 EditorCamera::GetViewMatrix() const {
    glm::quat orientation = GetOrientationImpl(m_Pitch, m_Yaw);
    glm::vec3 up = glm::rotate(orientation, glm::vec3(0.0f, 1.0f, 0.0f));
    return glm::lookAt(CalculatePosition(), m_FocalPoint, up);
}

glm::mat4 EditorCamera::GetProjectionMatrix(bool flipY) const {
    glm::mat4 proj = glm::perspective(glm::radians(m_FovDegrees), m_AspectRatio, m_NearClip, m_FarClip);
    if (flipY) {
        // Vulkan's clip space has +Y pointing down, opposite of the convention GLM assumes.
        proj[1][1] *= -1.0f;
    }
    return proj;
}

glm::mat4 EditorCamera::GetViewProjection(bool flipY) const {
    return GetProjectionMatrix(flipY) * GetViewMatrix();
}
