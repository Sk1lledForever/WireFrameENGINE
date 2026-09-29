#pragma once

#include "WireFrame/RHI/IRenderDevice.h"
#include "WireFrame/RHI/ICommandList.h"
#include "WireFrame/RHI/IBuffer.h"
#include "WireFrame/RHI/ITexture.h"
#include "WireFrame/RHI/IShader.h"
#include "WireFrame/RHI/IPipelineState.h"
#include "RHI/Vulkan/VulkanCommon.h"

#include <array>
#include <vector>

struct GLFWwindow;

namespace WireFrame {

class VulkanBuffer : public IBuffer {
public:
    VkBuffer buffer = VK_NULL_HANDLE;
    VkDeviceMemory memory = VK_NULL_HANDLE;
    uint64_t size = 0;
    uint32_t stride = 0;

    // Index buffers only.
    uint32_t indexCount = 0;

    // Uniform buffers only: persistently mapped pointer + the descriptor set that binds this
    // buffer at binding 0 (allocated against VulkanRenderDevice::m_UboSetLayout).
    void* mapped = nullptr;
    VkDescriptorSet uboDescriptorSet = VK_NULL_HANDLE;

    uint64_t GetSize() const override { return size; }
    uint32_t GetStride() const override { return stride; }
};

class VulkanShader : public IShader {
public:
    VkShaderModule module = VK_NULL_HANDLE;
    ShaderStage stage = ShaderStage::Vertex;

    ShaderStage GetStage() const override { return stage; }
};

class VulkanPipelineState : public IPipelineState {
public:
    VkPipelineLayout layout = VK_NULL_HANDLE;
    VkPipeline pipeline = VK_NULL_HANDLE;
};

// Offscreen render target: an image + view rendered into via its own VkRenderPass/VkFramebuffer,
// plus a VkDescriptorSet (allocated through ImGui_ImplVulkan_AddTexture) used to display it in
// the Editor's Viewport panel via ImGui::Image().
class VulkanTexture : public ITexture {
public:
    VkImage image = VK_NULL_HANDLE;
    VkDeviceMemory memory = VK_NULL_HANDLE;
    VkImageView view = VK_NULL_HANDLE;
    VkFramebuffer framebuffer = VK_NULL_HANDLE;
    VkRenderPass renderPass = VK_NULL_HANDLE; // owned by the render target (COLOR_ATTACHMENT_OPTIMAL -> SHADER_READ_ONLY_OPTIMAL)
    VkSampler sampler = VK_NULL_HANDLE;
    VkDescriptorSet imguiDescriptorSet = VK_NULL_HANDLE;
    VkImageLayout currentLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    uint32_t width = 0, height = 0;
    RHIFormat format = RHIFormat::RGBA8_UNORM;

    // Paired depth buffer (VK_FORMAT_D32_SFLOAT), always present - see IRenderDevice::CreateRenderTarget.
    // Stays in VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL for its whole lifetime.
    VkImage depthImage = VK_NULL_HANDLE;
    VkDeviceMemory depthMemory = VK_NULL_HANDLE;
    VkImageView depthView = VK_NULL_HANDLE;

    uint32_t GetWidth() const override { return width; }
    uint32_t GetHeight() const override { return height; }
    RHIFormat GetFormat() const override { return format; }
};

class VulkanCommandList : public ICommandList {
public:
    VkCommandBuffer cmdBuffer = VK_NULL_HANDLE; // non-owning, set per-frame by the device
    VkPipelineLayout currentPipelineLayout = VK_NULL_HANDLE; // set by SetPipeline, needed by SetUniformBuffer

    void SetViewport(const RHIViewport& viewport) override;
    void SetScissorRect(const RHIRect& rect) override;
    void SetPipeline(const Ref<IPipelineState>& pipeline) override;
    void SetVertexBuffer(const Ref<IBuffer>& buffer) override;
    void SetIndexBuffer(const Ref<IBuffer>& buffer) override;
    void SetUniformBuffer(const Ref<IBuffer>& buffer) override;
    void Draw(uint32_t vertexCount, uint32_t startVertex) override;
    void DrawIndexed(uint32_t indexCount, uint32_t startIndex, int32_t baseVertex) override;
};

class VulkanRenderDevice : public IRenderDevice {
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

    GraphicsAPI GetAPI() const override { return GraphicsAPI::Vulkan; }

private:
    void CreateSwapChain(uint32_t width, uint32_t height);
    void DestroySwapChain();
    uint32_t FindMemoryType(uint32_t typeFilter, VkMemoryPropertyFlags properties);
    void CreateBufferInternal(VkDeviceSize size, VkBufferUsageFlags usage, VkMemoryPropertyFlags properties,
                               VkBuffer& outBuffer, VkDeviceMemory& outMemory);
    VkCommandBuffer BeginSingleTimeCommands();
    void EndSingleTimeCommands(VkCommandBuffer cmd);
    void CreateDepthResourcesForTexture(VulkanTexture& texture, uint32_t width, uint32_t height);
    void DestroyDepthResourcesForTexture(VulkanTexture& texture);

    GLFWwindow* m_Window = nullptr;
    uint32_t m_Width = 0, m_Height = 0;

    VkInstance m_Instance = VK_NULL_HANDLE;
    VkDebugUtilsMessengerEXT m_DebugMessenger = VK_NULL_HANDLE;
    VkSurfaceKHR m_Surface = VK_NULL_HANDLE;
    VkPhysicalDevice m_PhysicalDevice = VK_NULL_HANDLE;
    VkDevice m_Device = VK_NULL_HANDLE;
    VkQueue m_GraphicsQueue = VK_NULL_HANDLE;
    uint32_t m_GraphicsQueueFamily = 0;

    VkSwapchainKHR m_SwapChain = VK_NULL_HANDLE;
    VkFormat m_SwapChainFormat = VK_FORMAT_B8G8R8A8_UNORM;
    VkExtent2D m_SwapChainExtent{};
    std::vector<VkImage> m_SwapChainImages;
    std::vector<VkImageView> m_SwapChainImageViews;
    std::vector<VkFramebuffer> m_SwapChainFramebuffers;
    VkRenderPass m_SwapChainRenderPass = VK_NULL_HANDLE; // presents ImGui draw data over the backbuffer

    VkCommandPool m_CommandPool = VK_NULL_HANDLE;
    std::array<VkCommandBuffer, kFramesInFlight> m_CommandBuffers{};
    std::array<VkSemaphore, kFramesInFlight> m_ImageAvailableSemaphores{};
    std::array<VkSemaphore, kFramesInFlight> m_RenderFinishedSemaphores{};
    std::array<VkFence, kFramesInFlight> m_InFlightFences{};

    VkDescriptorPool m_ImGuiDescriptorPool = VK_NULL_HANDLE;

    // Every pipeline created by CreatePipeline uses this one descriptor set layout (a single
    // uniform buffer at binding 0), and every uniform buffer gets one descriptor set allocated
    // from m_UboDescriptorPool against it - see CreateUniformBuffer/CreatePipeline.
    VkDescriptorSetLayout m_UboSetLayout = VK_NULL_HANDLE;
    VkDescriptorPool m_UboDescriptorPool = VK_NULL_HANDLE;

    uint32_t m_CurrentFrame = 0;
    uint32_t m_CurrentImageIndex = 0;

    VulkanCommandList m_CommandList;

    bool m_ImGuiInitialized = false;
};

} // namespace WireFrame
