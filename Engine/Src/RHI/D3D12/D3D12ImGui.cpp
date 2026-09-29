#include "RHI/D3D12/D3D12RenderDevice.h"
#include <imgui.h>
#include <imgui_impl_dx12.h>
#include <imgui_impl_glfw.h>

namespace WireFrame {

// ---------------------------------------------------------------------------
// InitImGuiBackend
// ---------------------------------------------------------------------------
void D3D12RenderDevice::InitImGuiBackend(void* nativeWindowHandle) {
    if (m_ImGuiInitialized) return;

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;

    ImGui::StyleColorsDark();

    // install_callbacks = true: ImGui chains to the input callbacks GlfwWindow already installed.
    ImGui_ImplGlfw_InitForOther(static_cast<GLFWwindow*>(nativeWindowHandle), true);

    // Slot 0 of the shader-visible SRV heap is reserved for ImGui's font texture. We use the
    // backend's legacy single-descriptor mode (still supported alongside the newer dynamic
    // texture allocator callbacks) since we only ever hand it that one descriptor ourselves -
    // our own render targets are sampled directly via their own SRV handles, bypassing ImGui's
    // texture management entirely.
    D3D12_CPU_DESCRIPTOR_HANDLE fontSrvCpuHandle = m_SrvHeap->GetCPUDescriptorHandleForHeapStart();
    D3D12_GPU_DESCRIPTOR_HANDLE fontSrvGpuHandle = m_SrvHeap->GetGPUDescriptorHandleForHeapStart();

    ImGui_ImplDX12_InitInfo initInfo{};
    initInfo.Device = m_Device.Get();
    initInfo.CommandQueue = m_CommandQueue.Get();
    initInfo.NumFramesInFlight = static_cast<int>(kFrameCount);
    initInfo.RTVFormat = DXGI_FORMAT_R8G8B8A8_UNORM;
    initInfo.DSVFormat = DXGI_FORMAT_UNKNOWN;
    initInfo.SrvDescriptorHeap = m_SrvHeap.Get();
    initInfo.LegacySingleSrvCpuDescriptor = fontSrvCpuHandle;
    initInfo.LegacySingleSrvGpuDescriptor = fontSrvGpuHandle;

    ImGui_ImplDX12_Init(&initInfo);

    m_ImGuiInitialized = true;

    WF_CORE_INFO("Dear ImGui D3D12 backend initialized");
}

// ---------------------------------------------------------------------------
// ShutdownImGuiBackend
// ---------------------------------------------------------------------------
void D3D12RenderDevice::ShutdownImGuiBackend() {
    if (!m_ImGuiInitialized) return;

    WaitForGpu();

    ImGui_ImplDX12_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();

    m_ImGuiInitialized = false;
}

// ---------------------------------------------------------------------------
// NewImGuiFrame
// ---------------------------------------------------------------------------
void D3D12RenderDevice::NewImGuiFrame() {
    ImGui_ImplDX12_NewFrame();
    ImGui_ImplGlfw_NewFrame();
}

// ---------------------------------------------------------------------------
// RenderImGuiDrawData
// ---------------------------------------------------------------------------
void D3D12RenderDevice::RenderImGuiDrawData() {
    // BeginFrame() bound the swapchain backbuffer as the active render target, but the app's own
    // OnRender() (see EditorApp::OnRender) typically switches the bound RTV to an offscreen scene
    // target via BeginRenderPass/EndRenderPass in between - and leaves that offscreen texture
    // transitioned to PIXEL_SHADER_RESOURCE state. ImGui_ImplDX12_RenderDrawData does not bind a
    // render target itself (it assumes the caller already has one bound), so we must rebind the
    // backbuffer here before it draws, or ImGui ends up recording draws against a resource that's
    // no longer in a valid render-target state.
    D3D12_CPU_DESCRIPTOR_HANDLE rtvHandle = m_RtvHeap->GetCPUDescriptorHandleForHeapStart();
    rtvHandle.ptr += static_cast<SIZE_T>(m_FrameIndex) * m_RtvDescriptorSize;
    m_CommandList.cmdList->OMSetRenderTargets(1, &rtvHandle, FALSE, nullptr);

    D3D12_VIEWPORT viewport{ 0.0f, 0.0f, static_cast<float>(m_Width), static_cast<float>(m_Height), 0.0f, 1.0f };
    D3D12_RECT scissor{ 0, 0, static_cast<LONG>(m_Width), static_cast<LONG>(m_Height) };
    m_CommandList.cmdList->RSSetViewports(1, &viewport);
    m_CommandList.cmdList->RSSetScissorRects(1, &scissor);

    ImGui_ImplDX12_RenderDrawData(ImGui::GetDrawData(), m_CommandList.cmdList);
}

// ---------------------------------------------------------------------------
// GetImGuiTextureID
// ---------------------------------------------------------------------------
// Dear ImGui's default ImTextureID is a 64-bit integer (ImU64) holding whatever the renderer
// backend defines as its native texture identifier - for imgui_impl_dx12 that is the .ptr value
// of the SRV's GPU descriptor handle (see ImGui_ImplDX12_UpdateTexture in imgui_impl_dx12.cpp).
// ImTextureRef (what ImGui::Image() now takes) has an implicit constructor from a raw void*
// that casts it straight back to ImTextureID, so returning the GPU handle reinterpreted as a
// void* round-trips correctly through ImGui::Image(device->GetImGuiTextureID(target), ...).
void* D3D12RenderDevice::GetImGuiTextureID(const Ref<ITexture>& target) {
    if (!target) return nullptr;
    auto* d3dTexture = static_cast<D3D12Texture*>(target.get());
    return reinterpret_cast<void*>(static_cast<uintptr_t>(d3dTexture->srvGpuHandle.ptr));
}

} // namespace WireFrame
