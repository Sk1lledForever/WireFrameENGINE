#pragma once

#include "WireFrame/RHI/IRenderDevice.h"
#include "WireFrame/RHI/ICommandList.h"
#include "WireFrame/RHI/IBuffer.h"
#include "WireFrame/RHI/ITexture.h"
#include "WireFrame/RHI/IShader.h"
#include "WireFrame/RHI/IPipelineState.h"
#include "RHI/D3D12/D3D12Common.h"

#include <array>
#include <vector>

namespace WireFrame {

class D3D12Buffer : public IBuffer {
public:
    ComPtr<ID3D12Resource> resource;
    D3D12_VERTEX_BUFFER_VIEW vbView{};
    // Index buffers only.
    D3D12_INDEX_BUFFER_VIEW ibView{};
    uint32_t indexCount = 0;
    uint64_t size = 0;
    uint32_t stride = 0;

    // Uniform buffers only: persistently mapped upload-heap pointer, written by UpdateUniformBuffer.
    void* mappedPtr = nullptr;

    uint64_t GetSize() const override { return size; }
    uint32_t GetStride() const override { return stride; }
};

class D3D12Shader : public IShader {
public:
    ComPtr<ID3DBlob> blob;
    ShaderStage stage = ShaderStage::Vertex;

    ShaderStage GetStage() const override { return stage; }
};

class D3D12PipelineState : public IPipelineState {
public:
    ComPtr<ID3D12RootSignature> rootSignature;
    ComPtr<ID3D12PipelineState> pso;
    D3D12_PRIMITIVE_TOPOLOGY topology = D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST;
};

// Offscreen render target: a color resource with an RTV (for drawing into) and an SRV
// (for sampling from Dear ImGui when displayed in the Viewport panel). Tracks its own
// D3D12_RESOURCE_STATES so BeginRenderPass/EndRenderPass can insert the right barriers.
class D3D12Texture : public ITexture {
public:
    ComPtr<ID3D12Resource> resource;
    D3D12_CPU_DESCRIPTOR_HANDLE rtvHandle{};
    D3D12_CPU_DESCRIPTOR_HANDLE srvCpuHandle{};
    D3D12_GPU_DESCRIPTOR_HANDLE srvGpuHandle{};
    D3D12_RESOURCE_STATES currentState = D3D12_RESOURCE_STATE_COMMON;
    uint32_t width = 0;
    uint32_t height = 0;
    RHIFormat format = RHIFormat::RGBA8_UNORM;

    // Paired depth buffer (RHIFormat::D32_FLOAT), always present - see IRenderDevice::CreateRenderTarget.
    // Stays in D3D12_RESOURCE_STATE_DEPTH_WRITE for its whole lifetime; it is never sampled.
    ComPtr<ID3D12Resource> depthResource;
    D3D12_CPU_DESCRIPTOR_HANDLE dsvHandle{};

    uint32_t GetWidth() const override { return width; }
    uint32_t GetHeight() const override { return height; }
    RHIFormat GetFormat() const override { return format; }
};

class D3D12CommandList : public ICommandList {
public:
    ID3D12GraphicsCommandList* cmdList = nullptr; // non-owning, set per-frame by the device

    void SetViewport(const RHIViewport& viewport) override;
    void SetScissorRect(const RHIRect& rect) override;
    void SetPipeline(const Ref<IPipelineState>& pipeline) override;
    void SetVertexBuffer(const Ref<IBuffer>& buffer) override;
    void SetIndexBuffer(const Ref<IBuffer>& buffer) override;
    void SetUniformBuffer(const Ref<IBuffer>& buffer) override;
    void Draw(uint32_t vertexCount, uint32_t startVertex) override;
    void DrawIndexed(uint32_t indexCount, uint32_t startIndex, int32_t baseVertex) override;
};

class D3D12RenderDevice : public IRenderDevice {
public:
    void Init(void* nativeWindowHandle, uint32_t width, uint32_t height) override;
    void Shutdown() override;
    void OnResize(uint32_t width, uint32_t height) override;

    void BeginFrame() override;
    void EndFrame() override;
    ICommandList* GetCommandList() override { return &m_CommandList; }

    Ref<IShader> CreateShaderFromFile(const ShaderDesc& desc) override;
    Ref<IBuffer> CreateVertexBuffer(const void* data, uint64_t size, uint32_t stride) override;
    Ref<IBuffer> CreateIndexBuffer(const void* data, uint64_t size, uint32_t indexCount) override;
    Ref<IPipelineState> CreatePipeline(const PipelineDesc& desc) override;

    Ref<IBuffer> CreateUniformBuffer(uint64_t size) override;
    void UpdateUniformBuffer(const Ref<IBuffer>& buffer, const void* data, uint64_t size) override;

    Ref<ITexture> CreateRenderTarget(uint32_t width, uint32_t height) override;
    void ResizeRenderTarget(const Ref<ITexture>& target, uint32_t width, uint32_t height) override;

    void BeginRenderPass(const Ref<ITexture>& target, const RHIClearColor& clearColor) override;
    void EndRenderPass(const Ref<ITexture>& target) override;

    void InitImGuiBackend(void* nativeWindowHandle) override;
    void ShutdownImGuiBackend() override;
    void NewImGuiFrame() override;
    void RenderImGuiDrawData() override;
    void* GetImGuiTextureID(const Ref<ITexture>& target) override;

    GraphicsAPI GetAPI() const override { return GraphicsAPI::D3D12; }

private:
    void CreateSwapChainResources();
    void WaitForGpu();
    void MoveToNextFrame();
    D3D12_CPU_DESCRIPTOR_HANDLE AllocateSrvDescriptor(D3D12_GPU_DESCRIPTOR_HANDLE& outGpuHandle);
    D3D12_CPU_DESCRIPTOR_HANDLE AllocateDsvDescriptor();
    void CreateDepthBufferForTexture(D3D12Texture& texture, uint32_t width, uint32_t height);

    HWND m_Hwnd = nullptr;
    uint32_t m_Width = 0, m_Height = 0;

    ComPtr<IDXGIFactory6> m_Factory;
    ComPtr<ID3D12Device> m_Device;
    ComPtr<ID3D12CommandQueue> m_CommandQueue;
    ComPtr<IDXGISwapChain3> m_SwapChain;

    ComPtr<ID3D12DescriptorHeap> m_RtvHeap;
    ComPtr<ID3D12DescriptorHeap> m_SrvHeap; // shader-visible: [0] = ImGui font, [1..] = render target SRVs
    ComPtr<ID3D12DescriptorHeap> m_DsvHeap; // one DSV per offscreen render target's paired depth buffer
    UINT m_RtvDescriptorSize = 0;
    UINT m_SrvDescriptorSize = 0;
    UINT m_DsvDescriptorSize = 0;
    UINT m_SrvHeapNextIndex = 1; // slot 0 reserved for ImGui font texture
    UINT m_DsvHeapNextIndex = 0;

    std::array<ComPtr<ID3D12Resource>, kFrameCount> m_BackBuffers;
    std::array<ComPtr<ID3D12CommandAllocator>, kFrameCount> m_CommandAllocators;
    std::array<UINT64, kFrameCount> m_FrameFenceValues{};

    ComPtr<ID3D12GraphicsCommandList> m_GraphicsCommandList;
    ComPtr<ID3D12Fence> m_Fence;
    HANDLE m_FenceEvent = nullptr;
    UINT64 m_FenceValue = 0;
    UINT m_FrameIndex = 0;

    D3D12CommandList m_CommandList; // thin wrapper bound to m_GraphicsCommandList each frame

    bool m_ImGuiInitialized = false;
};

} // namespace WireFrame
