#include "WireFrame/Renderer/Mesh.h"
#include "WireFrame/RHI/IRenderDevice.h"
#include "WireFrame/Core/Log.h"
#include "WireFrame/Core/Assert.h"

#define TINYOBJLOADER_IMPLEMENTATION
#include <tiny_obj_loader.h>

#include <glm/glm.hpp>
#include <glm/geometric.hpp>

#include <cstddef>
#include <iterator>
#include <vector>

namespace WireFrame {

Ref<Mesh> Mesh::CreateCube(IRenderDevice& device) {
    // 8 corners of a unit cube, each given a distinct color so depth-correct occlusion is obvious
    // (a wrong depth test shows the wrong face's color through the "front" one).
    float vertices[] = {
        -0.5f, -0.5f, -0.5f,   1.0f, 0.0f, 0.0f, // 0
         0.5f, -0.5f, -0.5f,   0.0f, 1.0f, 0.0f, // 1
         0.5f,  0.5f, -0.5f,   0.0f, 0.0f, 1.0f, // 2
        -0.5f,  0.5f, -0.5f,   1.0f, 1.0f, 0.0f, // 3
        -0.5f, -0.5f,  0.5f,   1.0f, 0.0f, 1.0f, // 4
         0.5f, -0.5f,  0.5f,   0.0f, 1.0f, 1.0f, // 5
         0.5f,  0.5f,  0.5f,   1.0f, 1.0f, 1.0f, // 6
        -0.5f,  0.5f,  0.5f,   1.0f, 0.5f, 0.0f, // 7
    };
    uint32_t indices[] = {
        0, 1, 2,  0, 2, 3, // back
        4, 6, 5,  4, 7, 6, // front
        0, 3, 7,  0, 7, 4, // left
        1, 5, 6,  1, 6, 2, // right
        0, 4, 5,  0, 5, 1, // bottom
        3, 2, 6,  3, 6, 7, // top
    };

    auto mesh = MakeRef<Mesh>();
    mesh->vertexBuffer = device.CreateVertexBuffer(vertices, sizeof(vertices), sizeof(float) * 6);
    mesh->indexBuffer = device.CreateIndexBuffer(indices, sizeof(indices), static_cast<uint32_t>(std::size(indices)));
    mesh->indexCount = static_cast<uint32_t>(std::size(indices));
    return mesh;
}

Ref<Mesh> Mesh::LoadFromFile(IRenderDevice& device, const std::string& path) {
    tinyobj::attrib_t attrib;
    std::vector<tinyobj::shape_t> shapes;
    std::vector<tinyobj::material_t> materials;
    std::string warn, err;

    if (!tinyobj::LoadObj(&attrib, &shapes, &materials, &warn, &err, path.c_str())) {
        WF_CORE_ERROR("Mesh::LoadFromFile('{0}') failed: {1}", path, err);
        return nullptr;
    }
    if (!warn.empty()) {
        WF_CORE_WARN("Mesh::LoadFromFile('{0}'): {1}", path, warn);
    }

    std::vector<float> vertices; // position(3) + color(3) per vertex, matching PipelineDesc::inputLayout
    std::vector<uint32_t> indices;

    for (const auto& shape : shapes) {
        size_t indexOffset = 0;
        for (unsigned char faceVertexCount : shape.mesh.num_face_vertices) {
            WF_ASSERT(faceVertexCount == 3, "Mesh::LoadFromFile only supports triangulated OBJ files");

            glm::vec3 facePositions[3];
            for (int v = 0; v < 3; ++v) {
                tinyobj::index_t idx = shape.mesh.indices[indexOffset + v];
                facePositions[v] = {
                    attrib.vertices[3 * idx.vertex_index + 0],
                    attrib.vertices[3 * idx.vertex_index + 1],
                    attrib.vertices[3 * idx.vertex_index + 2],
                };
            }
            glm::vec3 normal = glm::normalize(glm::cross(
                facePositions[1] - facePositions[0], facePositions[2] - facePositions[0]));
            glm::vec3 color = glm::abs(normal);

            uint32_t baseIndex = static_cast<uint32_t>(vertices.size() / 6);
            for (const glm::vec3& position : facePositions) {
                vertices.insert(vertices.end(), {
                    position.x, position.y, position.z,
                    color.x, color.y, color.z,
                });
            }
            indices.push_back(baseIndex + 0);
            indices.push_back(baseIndex + 1);
            indices.push_back(baseIndex + 2);

            indexOffset += faceVertexCount;
        }
    }

    auto mesh = MakeRef<Mesh>();
    mesh->vertexBuffer = device.CreateVertexBuffer(vertices.data(), vertices.size() * sizeof(float), sizeof(float) * 6);
    mesh->indexBuffer = device.CreateIndexBuffer(indices.data(), indices.size() * sizeof(uint32_t), static_cast<uint32_t>(indices.size()));
    mesh->indexCount = static_cast<uint32_t>(indices.size());
    return mesh;
}

} // namespace WireFrame
