// VulkanImGuiBackend.cpp - Dear ImGui glue (Init/Shutdown/NewFrame/RenderDrawData/TextureID).
// Editor code stays backend-agnostic by only ever calling through IRenderDevice.

#include "RHI/Vulkan/VulkanRenderDevice.h"
#include "Platform/Win32/Win32Window.h"

#include <imgui.h>
#include <imgui_impl_vulkan.h>
#include <imgui_impl_win32.h>

namespace WireFrame {

void VulkanRenderDevice::InitImGuiBackend(void* nativeWindowHandle) {
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();

    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;

    ImGui::StyleColorsDark();

    ImGui_ImplWin32_Init(nativeWindowHandle);

    // The Win32 platform backend always advertises ImGuiBackendFlags_PlatformHasViewports
    // (it's capable of multi-viewport regardless of whether ViewportsEnable is actually turned
    // on), and ImGui_ImplVulkan_Init() asserts that this callback exists whenever that backend
    // flag is set - even though we don't enable multi-viewport - since the renderer backend is
    // API-agnostic about how a platform window's VkSurfaceKHR gets created. So the app (us) has
    // to provide it.
    ImGui::GetPlatformIO().Platform_CreateVkSurface = [](ImGuiViewport* vp, ImU64 vkInstance, const void* vkAllocator, ImU64* outVkSurface) -> int {
        VkWin32SurfaceCreateInfoKHR createInfo{ VK_STRUCTURE_TYPE_WIN32_SURFACE_CREATE_INFO_KHR };
        createInfo.hinstance = GetModuleHandle(nullptr);
        createInfo.hwnd = static_cast<HWND>(vp->PlatformHandle);
        return static_cast<int>(vkCreateWin32SurfaceKHR(
            reinterpret_cast<VkInstance>(vkInstance), &createInfo,
            reinterpret_cast<const VkAllocationCallbacks*>(vkAllocator),
            reinterpret_cast<VkSurfaceKHR*>(outVkSurface)));
    };

    VkPhysicalDeviceProperties deviceProps;
    vkGetPhysicalDeviceProperties(m_PhysicalDevice, &deviceProps);

    ImGui_ImplVulkan_InitInfo initInfo{};
    initInfo.ApiVersion = deviceProps.apiVersion;
    initInfo.Instance = m_Instance;
    initInfo.PhysicalDevice = m_PhysicalDevice;
    initInfo.Device = m_Device;
    initInfo.QueueFamily = m_GraphicsQueueFamily;
    initInfo.Queue = m_GraphicsQueue;
    initInfo.DescriptorPool = m_ImGuiDescriptorPool;
    initInfo.DescriptorPoolSize = 0; // we supply DescriptorPool ourselves
    initInfo.MinImageCount = static_cast<uint32_t>(m_SwapChainImages.size());
    initInfo.ImageCount = static_cast<uint32_t>(m_SwapChainImages.size());
    initInfo.PipelineInfoMain.RenderPass = m_SwapChainRenderPass; // classic render-pass path (no dynamic rendering)
    initInfo.PipelineInfoMain.Subpass = 0;
    initInfo.PipelineInfoMain.MSAASamples = VK_SAMPLE_COUNT_1_BIT;
    initInfo.UseDynamicRendering = false;
    initInfo.CheckVkResultFn = [](VkResult err) {
        if (err != VK_SUCCESS) {
            WF_CORE_ERROR("ImGui Vulkan backend call failed: VkResult = {0}", static_cast<int>(err));
        }
    };

    if (!ImGui_ImplVulkan_Init(&initInfo)) {
        WF_CORE_CRITICAL("ImGui_ImplVulkan_Init failed");
        throw std::runtime_error("Failed to initialize ImGui Vulkan backend");
    }

    // Font atlas upload happens automatically on the first NewFrame() in current imgui versions
    // (ImGuiBackendFlags_RendererHasTextures) - no manual one-off command buffer needed here.

    Window_SetImGuiHandlerEnabled(true);
    m_ImGuiInitialized = true;

    WF_CORE_INFO("ImGui Vulkan backend initialized");
}

void VulkanRenderDevice::ShutdownImGuiBackend() {
    if (!m_ImGuiInitialized) {
        return;
    }

    vkDeviceWaitIdle(m_Device);

    ImGui_ImplVulkan_Shutdown();
    ImGui_ImplWin32_Shutdown();
    ImGui::DestroyContext();

    Window_SetImGuiHandlerEnabled(false);
    m_ImGuiInitialized = false;

    WF_CORE_INFO("ImGui Vulkan backend shut down");
}

void VulkanRenderDevice::NewImGuiFrame() {
    ImGui_ImplVulkan_NewFrame();
    ImGui_ImplWin32_NewFrame();
}

void VulkanRenderDevice::RenderImGuiDrawData() {
    VkCommandBuffer cmd = m_CommandList.cmdBuffer;
    if (cmd == VK_NULL_HANDLE) {
        return; // frame was skipped (e.g. swapchain recreation happened mid-acquire)
    }

    VkClearValue clearValue{};
    clearValue.color = { 0.1f, 0.1f, 0.1f, 1.0f };

    VkRenderPassBeginInfo beginInfo{VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO};
    beginInfo.renderPass = m_SwapChainRenderPass;
    beginInfo.framebuffer = m_SwapChainFramebuffers[m_CurrentImageIndex];
    beginInfo.renderArea.offset = { 0, 0 };
    beginInfo.renderArea.extent = m_SwapChainExtent;
    beginInfo.clearValueCount = 1;
    beginInfo.pClearValues = &clearValue;

    vkCmdBeginRenderPass(cmd, &beginInfo, VK_SUBPASS_CONTENTS_INLINE);

    VkViewport viewport{};
    viewport.x = 0.0f;
    viewport.y = 0.0f;
    viewport.width = static_cast<float>(m_SwapChainExtent.width);
    viewport.height = static_cast<float>(m_SwapChainExtent.height);
    viewport.minDepth = 0.0f;
    viewport.maxDepth = 1.0f;
    vkCmdSetViewport(cmd, 0, 1, &viewport);

    VkRect2D scissor{};
    scissor.offset = { 0, 0 };
    scissor.extent = m_SwapChainExtent;
    vkCmdSetScissor(cmd, 0, 1, &scissor);

    ImGui_ImplVulkan_RenderDrawData(ImGui::GetDrawData(), cmd);

    vkCmdEndRenderPass(cmd);
}

void* VulkanRenderDevice::GetImGuiTextureID(const Ref<ITexture>& target) {
    auto* tex = static_cast<VulkanTexture*>(target.get());
    // ImTextureID is ImU64 in current Dear ImGui; ImTextureRef/ImGui::Image() can construct
    // implicitly from a void*, which is what IRenderDevice::GetImGuiTextureID hands back.
    return reinterpret_cast<void*>(tex->imguiDescriptorSet);
}

} // namespace WireFrame
