#pragma once

#include <glm/glm.hpp>

// Scene-view navigation camera for the Editor's Viewport panel (Unity/Unreal "scene camera"
// style, not a gameplay Camera component). Orbit-style: right-mouse-drag rotates around a focal
// point, scroll wheel dollies the distance in/out. Only updates while the viewport is focused.
class EditorCamera {
public:
    void OnUpdate(float deltaTime, bool viewportFocused);
    void SetViewportSize(float width, float height);

    glm::mat4 GetViewMatrix() const;
    // Vulkan's clip space has Y pointing down (opposite of the D3D/GL convention GLM assumes) -
    // pass flipY=true when the active IRenderDevice is Vulkan so the two backends render the
    // same way up.
    glm::mat4 GetProjectionMatrix(bool flipY) const;
    glm::mat4 GetViewProjection(bool flipY) const;

private:
    glm::vec3 CalculatePosition() const;

    glm::vec3 m_FocalPoint{ 0.0f, 0.0f, 0.0f };
    float m_Distance = 4.0f;
    float m_Yaw = 0.0f;   // radians, around world up
    float m_Pitch = 0.3f; // radians, around local right

    float m_FovDegrees = 45.0f;
    float m_AspectRatio = 16.0f / 9.0f;
    float m_NearClip = 0.1f;
    float m_FarClip = 100.0f;

    glm::vec2 m_LastMousePos{ 0.0f, 0.0f };
    bool m_HasLastMousePos = false;
};
