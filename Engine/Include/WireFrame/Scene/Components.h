#pragma once

#include "WireFrame/Core/Base.h"
#include "WireFrame/Renderer/Mesh.h"

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>
#include <string>

namespace WireFrame {

struct NameComponent {
    std::string name;
};

struct TransformComponent {
    glm::vec3 position{ 0.0f, 0.0f, 0.0f };
    glm::vec3 rotationEuler{ 0.0f, 0.0f, 0.0f }; // degrees, XYZ
    glm::vec3 scale{ 1.0f, 1.0f, 1.0f };

    glm::mat4 GetTransform() const {
        glm::mat4 rotation = glm::mat4_cast(glm::quat(glm::radians(rotationEuler)));
        return glm::translate(glm::mat4(1.0f), position)
             * rotation
             * glm::scale(glm::mat4(1.0f), scale);
    }
};

// Entities with a TransformComponent + MeshComponent are drawn every frame by EditorApp::OnRender.
struct MeshComponent {
    Ref<Mesh> mesh;
};

} // namespace WireFrame
