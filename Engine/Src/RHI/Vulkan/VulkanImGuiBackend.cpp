// VulkanImGuiBackend.cpp - Dear ImGui glue (Init/Shutdown/NewFrame/RenderDrawData/TextureID).
// Editor code stays backend-agnostic by only ever calling through IRenderDevice.

#include "RHI/Vulkan/VulkanRenderDevice.h"
#include <imgui.h>
#include <imgui_impl_glfw.h>
#include <imgui_impl_vulkan.h>

namespace WireFrame {

void VulkanRenderDevice::InitImGuiBackend(void* nativeWindowHandle) {
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();

    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;

    ImGui::StyleColorsDark();

    // install_callbacks = true: ImGui chains to the input callbacks GlfwWindow already installed.
    // The GLFW backend also provides Platform_CreateVkSurface (via glfwCreateWindowSurface), which
    // ImGui_ImplVulkan_Init asserts on whenever the platform backend advertises viewport support.
    ImGui_ImplGlfw_InitForVulkan(static_cast<GLFWwindow*>(nativeWindowHandle), true);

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

    m_ImGuiInitialized = true;

    WF_CORE_INFO("ImGui Vulkan backend initialized");
}

void VulkanRenderDevice::ShutdownImGuiBackend() {
    if (!m_ImGuiInitialized) {
        return;
    }

    vkDeviceWaitIdle(m_Device);

    ImGui_ImplVulkan_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();

    m_ImGuiInitialized = false;

    WF_CORE_INFO("ImGui Vulkan backend shut down");
}

void VulkanRenderDevice::NewImGuiFrame() {
    ImGui_ImplVulkan_NewFrame();
    ImGui_ImplGlfw_NewFrame();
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
