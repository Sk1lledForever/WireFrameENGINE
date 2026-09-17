#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace WireFrame {

enum class GraphicsAPI {
    D3D12,
    Vulkan
};

enum class ShaderStage {
    Vertex,
    Pixel
};

enum class RHIFormat {
    Unknown,
    RGBA8_UNORM,
    BGRA8_UNORM,
    R32G32_FLOAT,
    R32G32B32_FLOAT,
    R32G32B32A32_FLOAT,
    D32_FLOAT
};

enum class PrimitiveTopology {
    TriangleList
};

struct RHIViewport {
    float x = 0.0f;
    float y = 0.0f;
    float width = 0.0f;
    float height = 0.0f;
    float minDepth = 0.0f;
    float maxDepth = 1.0f;
};

struct RHIRect {
    int32_t x = 0;
    int32_t y = 0;
    uint32_t width = 0;
    uint32_t height = 0;
};

struct RHIClearColor {
    float r = 0.0f, g = 0.0f, b = 0.0f, a = 1.0f;
};

// Vertex layout element, describes one attribute inside the vertex buffer's stride.
struct InputElementDesc {
    std::string semanticName; // e.g. "POSITION", "COLOR" (D3D12) - mapped to location index for Vulkan
    uint32_t semanticIndex = 0;
    RHIFormat format = RHIFormat::R32G32B32_FLOAT;
    uint32_t offset = 0;
};

struct ShaderDesc {
    ShaderStage stage = ShaderStage::Vertex;
    std::string sourcePath;    // HLSL file path (D3D12) or GLSL file path (Vulkan, pre-.spv)
    std::string entryPoint = "main";
};

struct PipelineDesc {
    std::string vertexShaderPath;
    std::string pixelShaderPath;
    std::vector<InputElementDesc> inputLayout;
    uint32_t vertexStride = 0;
    PrimitiveTopology topology = PrimitiveTopology::TriangleList;
    RHIFormat colorFormat = RHIFormat::RGBA8_UNORM;
    // RHIFormat::Unknown (default) disables depth testing for this pipeline.
    RHIFormat depthFormat = RHIFormat::Unknown;
};

} // namespace WireFrame
