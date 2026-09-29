#include "RHI/D3D12/D3D12RenderDevice.h"

#include <dxgidebug.h>

#include <GLFW/glfw3.h>
#define GLFW_EXPOSE_NATIVE_WIN32
#include <GLFW/glfw3native.h>
#include <string>

namespace WireFrame {

namespace {
D3D12_RESOURCE_BARRIER MakeTransitionBarrier(ID3D12Resource* resource, D3D12_RESOURCE_STATES before, D3D12_RESOURCE_STATES after) {
    D3D12_RESOURCE_BARRIER barrier{};
    barrier.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
    barrier.Flags = D3D12_RESOURCE_BARRIER_FLAG_NONE;
    barrier.Transition.pResource = resource;
    barrier.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
    barrier.Transition.StateBefore = before;
    barrier.Transition.StateAfter = after;
    return barrier;
}
} // namespace

// ---------------------------------------------------------------------------
// Init
// ---------------------------------------------------------------------------
void D3D12RenderDevice::Init(void* nativeWindowHandle, uint32_t width, uint32_t height) {
    // The window layer hands out a GLFWwindow*; DXGI needs the underlying HWND.
    m_Hwnd = glfwGetWin32Window(static_cast<GLFWwindow*>(nativeWindowHandle));
    m_Width = width;
    m_Height = height;

    UINT dxgiFactoryFlags = 0;

#if defined(WF_DEBUG)
    {
        ComPtr<ID3D12Debug> debugController;
        if (SUCCEEDED(D3D12GetDebugInterface(IID_PPV_ARGS(&debugController)))) {
            debugController->EnableDebugLayer();
            dxgiFactoryFlags |= DXGI_CREATE_FACTORY_DEBUG;
            WF_CORE_INFO("D3D12 debug layer enabled");
        } else {
            WF_CORE_WARN("D3D12 debug layer requested but not available");
        }

        ComPtr<IDXGIInfoQueue> dxgiInfoQueue;
        if (SUCCEEDED(DXGIGetDebugInterface1(0, IID_PPV_ARGS(&dxgiInfoQueue)))) {
            dxgiFactoryFlags |= DXGI_CREATE_FACTORY_DEBUG;
        }
    }
#endif

    WF_D3D12_CHECK(CreateDXGIFactory2(dxgiFactoryFlags, IID_PPV_ARGS(&m_Factory)));

    // Pick the first hardware adapter that supports D3D12.
    ComPtr<IDXGIAdapter1> adapter;
    for (UINT adapterIndex = 0;
         m_Factory->EnumAdapterByGpuPreference(adapterIndex, DXGI_GPU_PREFERENCE_HIGH_PERFORMANCE, IID_PPV_ARGS(&adapter)) != DXGI_ERROR_NOT_FOUND;
         ++adapterIndex) {
        DXGI_ADAPTER_DESC1 desc{};
        adapter->GetDesc1(&desc);

        if (desc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) {
            adapter.Reset();
            continue;
        }

        if (SUCCEEDED(D3D12CreateDevice(adapter.Get(), D3D_FEATURE_LEVEL_11_0, _uuidof(ID3D12Device), nullptr))) {
            std::wstring wname(desc.Description);
            std::string name(wname.begin(), wname.end());
            WF_CORE_INFO("D3D12 adapter selected: {0}", name);
            break;
        }
        adapter.Reset();
    }

    if (!adapter) {
        WF_CORE_CRITICAL("No suitable D3D12 hardware adapter found");
        throw std::runtime_error("No suitable D3D12 hardware adapter found");
    }

    WF_D3D12_CHECK(D3D12CreateDevice(adapter.Get(), D3D_FEATURE_LEVEL_11_0, IID_PPV_ARGS(&m_Device)));

    // Direct command queue -----------------------------------------------------
    D3D12_COMMAND_QUEUE_DESC queueDesc{};
    queueDesc.Type = D3D12_COMMAND_LIST_TYPE_DIRECT;
    queueDesc.Flags = D3D12_COMMAND_QUEUE_FLAG_NONE;
    WF_D3D12_CHECK(m_Device->CreateCommandQueue(&queueDesc, IID_PPV_ARGS(&m_CommandQueue)));

    // Swapchain ------------------------------------------------------------------
    DXGI_SWAP_CHAIN_DESC1 swapChainDesc{};
    swapChainDesc.BufferCount = kFrameCount;
    swapChainDesc.Width = width;
    swapChainDesc.Height = height;
    swapChainDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    swapChainDesc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    swapChainDesc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
    swapChainDesc.SampleDesc.Count = 1;

    ComPtr<IDXGISwapChain1> swapChain1;
    WF_D3D12_CHECK(m_Factory->CreateSwapChainForHwnd(
        m_CommandQueue.Get(), m_Hwnd, &swapChainDesc, nullptr, nullptr, &swapChain1));

    // We handle Alt+Enter ourselves (not yet implemented) - avoid DXGI toggling fullscreen on us.
    WF_D3D12_CHECK(m_Factory->MakeWindowAssociation(m_Hwnd, DXGI_MWA_NO_ALT_ENTER));

    WF_D3D12_CHECK(swapChain1.As(&m_SwapChain));
    m_FrameIndex = m_SwapChain->GetCurrentBackBufferIndex();

    // Descriptor heaps -------------------------------------------------------------
    // RTV heap: kFrameCount backbuffers + a handful of extra slots for offscreen render targets.
    D3D12_DESCRIPTOR_HEAP_DESC rtvHeapDesc{};
    rtvHeapDesc.NumDescriptors = kFrameCount + 16;
    rtvHeapDesc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_RTV;
    rtvHeapDesc.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_NONE;
    WF_D3D12_CHECK(m_Device->CreateDescriptorHeap(&rtvHeapDesc, IID_PPV_ARGS(&m_RtvHeap)));
    m_RtvDescriptorSize = m_Device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV);

    // Shader-visible SRV/CBV/UAV heap: slot 0 reserved for ImGui's font texture, rest for
    // offscreen render target SRVs (and any future textures).
    D3D12_DESCRIPTOR_HEAP_DESC srvHeapDesc{};
    srvHeapDesc.NumDescriptors = 64;
    srvHeapDesc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV;
    srvHeapDesc.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE;
    WF_D3D12_CHECK(m_Device->CreateDescriptorHeap(&srvHeapDesc, IID_PPV_ARGS(&m_SrvHeap)));
    m_SrvDescriptorSize = m_Device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);

    // DSV heap: one depth-stencil view per offscreen render target's paired depth buffer.
    D3D12_DESCRIPTOR_HEAP_DESC dsvHeapDesc{};
    dsvHeapDesc.NumDescriptors = 16;
    dsvHeapDesc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_DSV;
    dsvHeapDesc.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_NONE;
    WF_D3D12_CHECK(m_Device->CreateDescriptorHeap(&dsvHeapDesc, IID_PPV_ARGS(&m_DsvHeap)));
    m_DsvDescriptorSize = m_Device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_DSV);

    CreateSwapChainResources();

    // Per-frame command allocators + one graphics command list ---------------------
    for (uint32_t i = 0; i < kFrameCount; ++i) {
        WF_D3D12_CHECK(m_Device->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, IID_PPV_ARGS(&m_CommandAllocators[i])));
    }

    WF_D3D12_CHECK(m_Device->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT,
        m_CommandAllocators[m_FrameIndex].Get(), nullptr, IID_PPV_ARGS(&m_GraphicsCommandList)));
    WF_D3D12_CHECK(m_GraphicsCommandList->Close());
    m_CommandList.cmdList = m_GraphicsCommandList.Get();

    // Fence -------------------------------------------------------------------------
    // m_FrameFenceValues all start at 0 (default-initialized) - each slot's target fence value
    // is only set once EndFrame has actually submitted work for that frame index, so BeginFrame's
    // wait below is a no-op for the first kFrameCount frames (GetCompletedValue() starts at 0 too).
    WF_D3D12_CHECK(m_Device->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&m_Fence)));

    m_FenceEvent = CreateEvent(nullptr, FALSE, FALSE, nullptr);
    if (!m_FenceEvent) {
        WF_CORE_CRITICAL("Failed to create fence event");
        throw std::runtime_error("Failed to create fence event");
    }

    WF_CORE_INFO("D3D12RenderDevice initialized ({0}x{1})", width, height);
}

void D3D12RenderDevice::CreateSwapChainResources() {
    D3D12_CPU_DESCRIPTOR_HANDLE rtvHandle = m_RtvHeap->GetCPUDescriptorHandleForHeapStart();
    for (uint32_t i = 0; i < kFrameCount; ++i) {
        WF_D3D12_CHECK(m_SwapChain->GetBuffer(i, IID_PPV_ARGS(&m_BackBuffers[i])));
        m_Device->CreateRenderTargetView(m_BackBuffers[i].Get(), nullptr, rtvHandle);
        rtvHandle.ptr += m_RtvDescriptorSize;
    }
}

// ---------------------------------------------------------------------------
// Shutdown
// ---------------------------------------------------------------------------
void D3D12RenderDevice::Shutdown() {
    WaitForGpu();

    if (m_FenceEvent) {
        CloseHandle(m_FenceEvent);
        m_FenceEvent = nullptr;
    }
}

// ---------------------------------------------------------------------------
// OnResize
// ---------------------------------------------------------------------------
void D3D12RenderDevice::OnResize(uint32_t width, uint32_t height) {
    if (width == 0 || height == 0) return;
    if (width == m_Width && height == m_Height) return;

    WaitForGpu();

    for (uint32_t i = 0; i < kFrameCount; ++i) {
        m_BackBuffers[i].Reset();
    }

    DXGI_SWAP_CHAIN_DESC desc{};
    m_SwapChain->GetDesc(&desc);
    WF_D3D12_CHECK(m_SwapChain->ResizeBuffers(kFrameCount, width, height, desc.BufferDesc.Format, desc.Flags));

    m_FrameIndex = m_SwapChain->GetCurrentBackBufferIndex();
    CreateSwapChainResources();

    m_Width = width;
    m_Height = height;

    WF_CORE_INFO("D3D12RenderDevice resized to {0}x{1}", width, height);
}

// ---------------------------------------------------------------------------
// BeginFrame / EndFrame
// ---------------------------------------------------------------------------
void D3D12RenderDevice::BeginFrame() {
    // Wait until the GPU has finished with this frame's resources before reusing them.
    const UINT64 waitValue = m_FrameFenceValues[m_FrameIndex];
    if (m_Fence->GetCompletedValue() < waitValue) {
        WF_D3D12_CHECK(m_Fence->SetEventOnCompletion(waitValue, m_FenceEvent));
        WaitForSingleObjectEx(m_FenceEvent, INFINITE, FALSE);
    }

    WF_D3D12_CHECK(m_CommandAllocators[m_FrameIndex]->Reset());
    WF_D3D12_CHECK(m_GraphicsCommandList->Reset(m_CommandAllocators[m_FrameIndex].Get(), nullptr));
    m_CommandList.cmdList = m_GraphicsCommandList.Get();

    // The shader-visible SRV heap must be bound every frame right after reset - only one such
    // heap can be bound at a time, and ImGui rendering later in the frame needs it already bound.
    ID3D12DescriptorHeap* heaps[] = { m_SrvHeap.Get() };
    m_GraphicsCommandList->SetDescriptorHeaps(1, heaps);

    ID3D12Resource* backBuffer = m_BackBuffers[m_FrameIndex].Get();
    D3D12_RESOURCE_BARRIER toRT = MakeTransitionBarrier(
        backBuffer, D3D12_RESOURCE_STATE_PRESENT, D3D12_RESOURCE_STATE_RENDER_TARGET);
    m_GraphicsCommandList->ResourceBarrier(1, &toRT);

    D3D12_CPU_DESCRIPTOR_HANDLE rtvHandle = m_RtvHeap->GetCPUDescriptorHandleForHeapStart();
    rtvHandle.ptr += static_cast<SIZE_T>(m_FrameIndex) * m_RtvDescriptorSize;

    m_GraphicsCommandList->OMSetRenderTargets(1, &rtvHandle, FALSE, nullptr);

    const float clearColor[4] = { 0.05f, 0.05f, 0.07f, 1.0f };
    m_GraphicsCommandList->ClearRenderTargetView(rtvHandle, clearColor, 0, nullptr);

    D3D12_VIEWPORT viewport{ 0.0f, 0.0f, static_cast<float>(m_Width), static_cast<float>(m_Height), 0.0f, 1.0f };
    D3D12_RECT scissor{ 0, 0, static_cast<LONG>(m_Width), static_cast<LONG>(m_Height) };
    m_GraphicsCommandList->RSSetViewports(1, &viewport);
    m_GraphicsCommandList->RSSetScissorRects(1, &scissor);
}

void D3D12RenderDevice::EndFrame() {
    ID3D12Resource* backBuffer = m_BackBuffers[m_FrameIndex].Get();
    D3D12_RESOURCE_BARRIER toPresent = MakeTransitionBarrier(
        backBuffer, D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_PRESENT);
    m_GraphicsCommandList->ResourceBarrier(1, &toPresent);

    WF_D3D12_CHECK(m_GraphicsCommandList->Close());

    ID3D12CommandList* lists[] = { m_GraphicsCommandList.Get() };
    m_CommandQueue->ExecuteCommandLists(1, lists);

    WF_D3D12_CHECK(m_SwapChain->Present(1, 0));

    // Record the fence value this frame's GPU work will reach, so a future BeginFrame reusing
    // this frame index knows what to wait for before touching its allocator/resources again.
    const UINT64 fenceValueToSignal = ++m_FenceValue;
    WF_D3D12_CHECK(m_CommandQueue->Signal(m_Fence.Get(), fenceValueToSignal));
    m_FrameFenceValues[m_FrameIndex] = fenceValueToSignal;

    MoveToNextFrame();
}

// Flushes all outstanding GPU work - used at Shutdown and before resizing swapchain/render
// target resources, where every resource must be idle before being released/recreated.
void D3D12RenderDevice::WaitForGpu() {
    if (!m_CommandQueue || !m_Fence) return;

    const UINT64 fenceValueToSignal = ++m_FenceValue;
    WF_D3D12_CHECK(m_CommandQueue->Signal(m_Fence.Get(), fenceValueToSignal));

    if (m_Fence->GetCompletedValue() < fenceValueToSignal) {
        WF_D3D12_CHECK(m_Fence->SetEventOnCompletion(fenceValueToSignal, m_FenceEvent));
        WaitForSingleObjectEx(m_FenceEvent, INFINITE, FALSE);
    }
}

void D3D12RenderDevice::MoveToNextFrame() {
    m_FrameIndex = m_SwapChain->GetCurrentBackBufferIndex();
}

// ---------------------------------------------------------------------------
// Descriptor allocation
// ---------------------------------------------------------------------------
D3D12_CPU_DESCRIPTOR_HANDLE D3D12RenderDevice::AllocateSrvDescriptor(D3D12_GPU_DESCRIPTOR_HANDLE& outGpuHandle) {
    const UINT index = m_SrvHeapNextIndex++;

    D3D12_CPU_DESCRIPTOR_HANDLE cpuHandle = m_SrvHeap->GetCPUDescriptorHandleForHeapStart();
    cpuHandle.ptr += static_cast<SIZE_T>(index) * m_SrvDescriptorSize;

    D3D12_GPU_DESCRIPTOR_HANDLE gpuHandle = m_SrvHeap->GetGPUDescriptorHandleForHeapStart();
    gpuHandle.ptr += static_cast<UINT64>(index) * m_SrvDescriptorSize;

    outGpuHandle = gpuHandle;
    return cpuHandle;
}

D3D12_CPU_DESCRIPTOR_HANDLE D3D12RenderDevice::AllocateDsvDescriptor() {
    const UINT index = m_DsvHeapNextIndex++;

    D3D12_CPU_DESCRIPTOR_HANDLE cpuHandle = m_DsvHeap->GetCPUDescriptorHandleForHeapStart();
    cpuHandle.ptr += static_cast<SIZE_T>(index) * m_DsvDescriptorSize;
    return cpuHandle;
}

// Creates (or recreates, for resize) the D32_FLOAT depth buffer paired with an offscreen render
// target. Always resident in D3D12_RESOURCE_STATE_DEPTH_WRITE - it is only ever written to, never
// sampled, so no state transitions are needed around BeginRenderPass/EndRenderPass.
void D3D12RenderDevice::CreateDepthBufferForTexture(D3D12Texture& texture, uint32_t width, uint32_t height) {
    D3D12_HEAP_PROPERTIES heapProps{};
    heapProps.Type = D3D12_HEAP_TYPE_DEFAULT;

    D3D12_RESOURCE_DESC depthDesc{};
    depthDesc.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
    depthDesc.Width = width;
    depthDesc.Height = height;
    depthDesc.DepthOrArraySize = 1;
    depthDesc.MipLevels = 1;
    depthDesc.Format = DXGI_FORMAT_D32_FLOAT;
    depthDesc.SampleDesc.Count = 1;
    depthDesc.Flags = D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL;

    D3D12_CLEAR_VALUE depthClearValue{};
    depthClearValue.Format = DXGI_FORMAT_D32_FLOAT;
    depthClearValue.DepthStencil.Depth = 1.0f;
    depthClearValue.DepthStencil.Stencil = 0;

    WF_D3D12_CHECK(m_Device->CreateCommittedResource(
        &heapProps, D3D12_HEAP_FLAG_NONE, &depthDesc,
        D3D12_RESOURCE_STATE_DEPTH_WRITE, &depthClearValue, IID_PPV_ARGS(&texture.depthResource)));

    if (texture.dsvHandle.ptr == 0) {
        texture.dsvHandle = AllocateDsvDescriptor();
    }

    D3D12_DEPTH_STENCIL_VIEW_DESC dsvDesc{};
    dsvDesc.Format = DXGI_FORMAT_D32_FLOAT;
    dsvDesc.ViewDimension = D3D12_DSV_DIMENSION_TEXTURE2D;
    m_Device->CreateDepthStencilView(texture.depthResource.Get(), &dsvDesc, texture.dsvHandle);
}

} // namespace WireFrame
