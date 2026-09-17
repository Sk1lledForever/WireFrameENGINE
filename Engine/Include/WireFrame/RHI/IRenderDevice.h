#pragma once

#include "WireFrame/Core/Base.h"
#include "WireFrame/RHI/RHITypes.h"

namespace WireFrame {

class IBuffer;
class IShader;
class ITexture;
class IPipelineState;
class ICommandList;

// Backend-agnostic render device. Concrete implementations: D3D12RenderDevice, VulkanRenderDevice
// (see RHI/D3D12, RHI/Vulkan). Engine and Editor code must only ever program against this
// interface so both graphics APIs stay first-class citizens.
class WF_API IRenderDevice {
public:
    virtual ~IRenderDevice() = default;

    // Lifecycle -------------------------------------------------------------
    virtual void Init(void* nativeWindowHandle, uint32_t width, uint32_t height) = 0;
    virtual void Shutdown() = 0;
    virtual void OnResize(uint32_t width, uint32_t height) = 0;

    // Per-frame: acquires the swapchain backbuffer and opens the frame's command list.
    virtual void BeginFrame() = 0;
    // Executes the recorded command list, presents, and moves to the next frame.
    virtual void EndFrame() = 0;

    // The command list to record into for the current frame (valid between BeginFrame/EndFrame).
    virtual ICommandList* GetCommandList() = 0;

    // Resource creation -------------------------------------------------------
    virtual Ref<IShader> CreateShaderFromFile(const ShaderDesc& desc) = 0;
    virtual Ref<IBuffer> CreateVertexBuffer(const void* data, uint64_t size, uint32_t stride) = 0;
    // Indices are always uint32_t.
    virtual Ref<IBuffer> CreateIndexBuffer(const void* data, uint64_t size, uint32_t indexCount) = 0;
    virtual Ref<IPipelineState> CreatePipeline(const PipelineDesc& desc) = 0;

    // Small, host-visible/persistently-mapped buffer for per-draw shader data (currently: one
    // MVP matrix, bound via ICommandList::SetUniformBuffer at binding/register 0). Every pipeline
    // created by CreatePipeline is built expecting exactly this one binding - there is no generic
    // shader-resource-binding system yet.
    virtual Ref<IBuffer> CreateUniformBuffer(uint64_t size) = 0;
    virtual void UpdateUniformBuffer(const Ref<IBuffer>& buffer, const void* data, uint64_t size) = 0;

    // Offscreen scene render target, displayed inside the Editor's Viewport panel. Every render
    // target owns a paired depth buffer internally (RHIFormat::D32_FLOAT) - there is no way to
    // create a color-only target, since nothing in the engine renders without depth testing.
    virtual Ref<ITexture> CreateRenderTarget(uint32_t width, uint32_t height) = 0;
    virtual void ResizeRenderTarget(const Ref<ITexture>& target, uint32_t width, uint32_t height) = 0;

    // Begins/ends a render pass into an offscreen target (as opposed to the swapchain backbuffer).
    // Clears both the color and the paired depth buffer. EndRenderPass leaves the color target in
    // a shader-readable state so it can be sampled by ImGui.
    virtual void BeginRenderPass(const Ref<ITexture>& target, const RHIClearColor& clearColor) = 0;
    virtual void EndRenderPass(const Ref<ITexture>& target) = 0;

    // Dear ImGui glue ---------------------------------------------------------
    // Editor code stays backend-agnostic: it calls these instead of touching ImGui_ImplDX12/Vulkan directly.
    virtual void InitImGuiBackend(void* nativeWindowHandle) = 0;
    virtual void ShutdownImGuiBackend() = 0;
    virtual void NewImGuiFrame() = 0;
    virtual void RenderImGuiDrawData() = 0;
    // Returns an ImTextureID-compatible handle for the given render target so it can be
    // passed straight to ImGui::Image().
    virtual void* GetImGuiTextureID(const Ref<ITexture>& target) = 0;

    virtual GraphicsAPI GetAPI() const = 0;
};

} // namespace WireFrame
