// VulkanResources.cpp - shader/buffer/pipeline creation and the offscreen render-target
// lifecycle (CreateRenderTarget/ResizeRenderTarget/BeginRenderPass/EndRenderPass).

#include "RHI/Vulkan/VulkanRenderDevice.h"

#include <imgui.h>
#include <imgui_impl_vulkan.h>

#include <cstring>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

namespace WireFrame {

namespace {

// Single color format used consistently for every offscreen render target and for the pipelines
// created against them (CreatePipeline doesn't receive a target, so all pipelines are built to be
// render-pass-compatible with this format - see CreateOffscreenRenderPass below). This is
// independent of the swapchain's own format, which is negotiated separately in CreateSwapChain
// against whatever the surface actually supports.
constexpr VkFormat kOffscreenColorFormat = VK_FORMAT_B8G8R8A8_UNORM;
// Every offscreen render target owns a paired depth buffer at this format - see
// IRenderDevice::CreateRenderTarget and D3D12's equivalent CreateDepthBufferForTexture.
constexpr VkFormat kOffscreenDepthFormat = VK_FORMAT_D32_SFLOAT;

VkFormat ToVkFormat(RHIFormat format) {
    switch (format) {
        case RHIFormat::RGBA8_UNORM:        return VK_FORMAT_R8G8B8A8_UNORM;
        case RHIFormat::BGRA8_UNORM:        return VK_FORMAT_B8G8R8A8_UNORM;
        case RHIFormat::R32G32_FLOAT:       return VK_FORMAT_R32G32_SFLOAT;
        case RHIFormat::R32G32B32_FLOAT:    return VK_FORMAT_R32G32B32_SFLOAT;
        case RHIFormat::R32G32B32A32_FLOAT: return VK_FORMAT_R32G32B32A32_SFLOAT;
        case RHIFormat::D32_FLOAT:          return VK_FORMAT_D32_SFLOAT;
        case RHIFormat::Unknown:
        default:                            return VK_FORMAT_UNDEFINED;
    }
}

VkShaderModule LoadShaderModuleFromFile(VkDevice device, const std::string& path) {
    std::ifstream file(path, std::ios::ate | std::ios::binary);
    if (!file.is_open()) {
        WF_CORE_ERROR("Failed to open SPIR-V shader file: {0}", path);
        throw std::runtime_error("Failed to open SPIR-V shader file: " + path);
    }

    size_t fileSize = static_cast<size_t>(file.tellg());
    std::vector<char> buffer(fileSize);
    file.seekg(0);
    file.read(buffer.data(), static_cast<std::streamsize>(fileSize));
    file.close();

    VkShaderModuleCreateInfo createInfo{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};
    createInfo.codeSize = buffer.size();
    createInfo.pCode = reinterpret_cast<const uint32_t*>(buffer.data());

    VkShaderModule module = VK_NULL_HANDLE;
    WF_VK_CHECK(vkCreateShaderModule(device, &createInfo, nullptr, &module));
    return module;
}

// Describes "color attachment, format X, loadOp=CLEAR, initialLayout=UNDEFINED,
// finalLayout=SHADER_READ_ONLY_OPTIMAL" plus a paired depth attachment (format Y, loadOp=CLEAR,
// finalLayout=DEPTH_STENCIL_ATTACHMENT_OPTIMAL, never stored/read) - used both to build
// offscreen-target-compatible pipelines (CreatePipeline) and each VulkanTexture's own render pass
// (CreateRenderTarget). Per the Vulkan spec, render passes only need to be *compatible* (same
// attachment formats/sample counts) to be used interchangeably for pipeline binding, so each
// caller can own its own handle.
VkRenderPass CreateOffscreenRenderPass(VkDevice device, VkFormat colorFormat, VkFormat depthFormat) {
    VkAttachmentDescription colorAttachment{};
    colorAttachment.format = colorFormat;
    colorAttachment.samples = VK_SAMPLE_COUNT_1_BIT;
    colorAttachment.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
    colorAttachment.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    colorAttachment.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
    colorAttachment.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    colorAttachment.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    colorAttachment.finalLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;

    VkAttachmentDescription depthAttachment{};
    depthAttachment.format = depthFormat;
    depthAttachment.samples = VK_SAMPLE_COUNT_1_BIT;
    depthAttachment.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
    depthAttachment.storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    depthAttachment.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
    depthAttachment.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    depthAttachment.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    depthAttachment.finalLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;

    VkAttachmentDescription attachments[] = { colorAttachment, depthAttachment };

    VkAttachmentReference colorRef{};
    colorRef.attachment = 0;
    colorRef.layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;

    VkAttachmentReference depthRef{};
    depthRef.attachment = 1;
    depthRef.layout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;

    VkSubpassDescription subpass{};
    subpass.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
    subpass.colorAttachmentCount = 1;
    subpass.pColorAttachments = &colorRef;
    subpass.pDepthStencilAttachment = &depthRef;

    VkSubpassDependency dependencies[2]{};
    // external -> subpass 0: wait for any previous shader read (ImGui sampling this target) to
    // finish before we start writing to it as a color attachment, and make sure depth writes wait
    // their turn too.
    dependencies[0].srcSubpass = VK_SUBPASS_EXTERNAL;
    dependencies[0].dstSubpass = 0;
    dependencies[0].srcStageMask = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
    dependencies[0].srcAccessMask = VK_ACCESS_SHADER_READ_BIT;
    dependencies[0].dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT;
    dependencies[0].dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
    dependencies[0].dependencyFlags = VK_DEPENDENCY_BY_REGION_BIT;
    // subpass 0 -> external: the automatic UNDEFINED/COLOR_ATTACHMENT_OPTIMAL -> finalLayout
    // transition must finish before any later shader read (ImGui::Image sampling it).
    dependencies[1].srcSubpass = 0;
    dependencies[1].dstSubpass = VK_SUBPASS_EXTERNAL;
    dependencies[1].srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    dependencies[1].srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
    dependencies[1].dstStageMask = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
    dependencies[1].dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
    dependencies[1].dependencyFlags = VK_DEPENDENCY_BY_REGION_BIT;

    VkRenderPassCreateInfo renderPassInfo{VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO};
    renderPassInfo.attachmentCount = static_cast<uint32_t>(std::size(attachments));
    renderPassInfo.pAttachments = attachments;
    renderPassInfo.subpassCount = 1;
    renderPassInfo.pSubpasses = &subpass;
    renderPassInfo.dependencyCount = 2;
    renderPassInfo.pDependencies = dependencies;

    VkRenderPass renderPass = VK_NULL_HANDLE;
    WF_VK_CHECK(vkCreateRenderPass(device, &renderPassInfo, nullptr, &renderPass));
    return renderPass;
}

} // namespace

Ref<IShader> VulkanRenderDevice::CreateShaderFromFile(const ShaderDesc& desc) {
    auto shader = MakeRef<VulkanShader>();
    shader->stage = desc.stage;
    shader->module = LoadShaderModuleFromFile(m_Device, desc.sourcePath);

    WF_CORE_INFO("Loaded Vulkan shader module: {0}", desc.sourcePath);
    return shader;
}

Ref<IBuffer> VulkanRenderDevice::CreateVertexBuffer(const void* data, uint64_t size, uint32_t stride) {
    auto buffer = MakeRef<VulkanBuffer>();
    buffer->size = size;
    buffer->stride = stride;

    // Host-visible/coherent, no staging buffer - fine for static geometry at this milestone.
    CreateBufferInternal(size, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT,
        VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
        buffer->buffer, buffer->memory);

    void* mapped = nullptr;
    WF_VK_CHECK(vkMapMemory(m_Device, buffer->memory, 0, size, 0, &mapped));
    std::memcpy(mapped, data, static_cast<size_t>(size));
    vkUnmapMemory(m_Device, buffer->memory);

    WF_CORE_INFO("Created Vulkan vertex buffer ({0} bytes, stride {1})", size, stride);
    return buffer;
}

Ref<IBuffer> VulkanRenderDevice::CreateIndexBuffer(const void* data, uint64_t size, uint32_t indexCount) {
    auto buffer = MakeRef<VulkanBuffer>();
    buffer->size = size;
    buffer->stride = sizeof(uint32_t);
    buffer->indexCount = indexCount;

    // Host-visible/coherent, no staging buffer - fine for static geometry at this milestone.
    CreateBufferInternal(size, VK_BUFFER_USAGE_INDEX_BUFFER_BIT,
        VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
        buffer->buffer, buffer->memory);

    void* mapped = nullptr;
    WF_VK_CHECK(vkMapMemory(m_Device, buffer->memory, 0, size, 0, &mapped));
    std::memcpy(mapped, data, static_cast<size_t>(size));
    vkUnmapMemory(m_Device, buffer->memory);

    WF_CORE_INFO("Created Vulkan index buffer ({0} indices, {1} bytes)", indexCount, size);
    return buffer;
}

Ref<IBuffer> VulkanRenderDevice::CreateUniformBuffer(uint64_t size) {
    auto buffer = MakeRef<VulkanBuffer>();
    buffer->size = size;

    // Host-visible/coherent and kept persistently mapped - written every frame via plain memcpy.
    CreateBufferInternal(size, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT,
        VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
        buffer->buffer, buffer->memory);
    WF_VK_CHECK(vkMapMemory(m_Device, buffer->memory, 0, size, 0, &buffer->mapped));

    VkDescriptorSetAllocateInfo allocInfo{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
    allocInfo.descriptorPool = m_UboDescriptorPool;
    allocInfo.descriptorSetCount = 1;
    allocInfo.pSetLayouts = &m_UboSetLayout;
    WF_VK_CHECK(vkAllocateDescriptorSets(m_Device, &allocInfo, &buffer->uboDescriptorSet));

    VkDescriptorBufferInfo bufferInfo{};
    bufferInfo.buffer = buffer->buffer;
    bufferInfo.offset = 0;
    bufferInfo.range = size;

    VkWriteDescriptorSet write{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};
    write.dstSet = buffer->uboDescriptorSet;
    write.dstBinding = 0;
    write.descriptorCount = 1;
    write.descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
    write.pBufferInfo = &bufferInfo;
    vkUpdateDescriptorSets(m_Device, 1, &write, 0, nullptr);

    WF_CORE_INFO("Created Vulkan uniform buffer ({0} bytes)", size);
    return buffer;
}

void VulkanRenderDevice::UpdateUniformBuffer(const Ref<IBuffer>& buffer, const void* data, uint64_t size) {
    if (!buffer || !data) return;
    auto* vkBuffer = static_cast<VulkanBuffer*>(buffer.get());
    if (!vkBuffer->mapped) return;
    std::memcpy(vkBuffer->mapped, data, static_cast<size_t>(size));
}

Ref<IPipelineState> VulkanRenderDevice::CreatePipeline(const PipelineDesc& desc) {
    VkShaderModule vertModule = LoadShaderModuleFromFile(m_Device, desc.vertexShaderPath);
    VkShaderModule fragModule = LoadShaderModuleFromFile(m_Device, desc.pixelShaderPath);

    VkPipelineShaderStageCreateInfo vertStageInfo{VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO};
    vertStageInfo.stage = VK_SHADER_STAGE_VERTEX_BIT;
    vertStageInfo.module = vertModule;
    vertStageInfo.pName = "main";

    VkPipelineShaderStageCreateInfo fragStageInfo{VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO};
    fragStageInfo.stage = VK_SHADER_STAGE_FRAGMENT_BIT;
    fragStageInfo.module = fragModule;
    fragStageInfo.pName = "main";

    VkPipelineShaderStageCreateInfo stages[] = { vertStageInfo, fragStageInfo };

    VkVertexInputBindingDescription binding{};
    binding.binding = 0;
    binding.stride = desc.vertexStride;
    binding.inputRate = VK_VERTEX_INPUT_RATE_VERTEX;

    std::vector<VkVertexInputAttributeDescription> attributes;
    attributes.reserve(desc.inputLayout.size());
    for (uint32_t i = 0; i < desc.inputLayout.size(); ++i) {
        const InputElementDesc& elem = desc.inputLayout[i];
        VkVertexInputAttributeDescription attr{};
        attr.location = i;
        attr.binding = 0;
        attr.format = ToVkFormat(elem.format);
        attr.offset = elem.offset;
        attributes.push_back(attr);
    }

    VkPipelineVertexInputStateCreateInfo vertexInputInfo{VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
    vertexInputInfo.vertexBindingDescriptionCount = 1;
    vertexInputInfo.pVertexBindingDescriptions = &binding;
    vertexInputInfo.vertexAttributeDescriptionCount = static_cast<uint32_t>(attributes.size());
    vertexInputInfo.pVertexAttributeDescriptions = attributes.data();

    VkPipelineInputAssemblyStateCreateInfo inputAssembly{VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO};
    inputAssembly.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
    inputAssembly.primitiveRestartEnable = VK_FALSE;

    // Viewport/scissor are dynamic (set per-render-pass in BeginRenderPass), so we don't need to
    // bake the render target size into the pipeline.
    VkPipelineViewportStateCreateInfo viewportState{VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO};
    viewportState.viewportCount = 1;
    viewportState.scissorCount = 1;

    VkPipelineRasterizationStateCreateInfo rasterizer{VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO};
    rasterizer.depthClampEnable = VK_FALSE;
    rasterizer.rasterizerDiscardEnable = VK_FALSE;
    rasterizer.polygonMode = VK_POLYGON_MODE_FILL;
    rasterizer.lineWidth = 1.0f;
    rasterizer.cullMode = VK_CULL_MODE_NONE;
    rasterizer.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;
    rasterizer.depthBiasEnable = VK_FALSE;

    VkPipelineMultisampleStateCreateInfo multisampling{VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO};
    multisampling.sampleShadingEnable = VK_FALSE;
    multisampling.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;

    // RHIFormat::Unknown (default) means this pipeline draws with depth testing disabled - the
    // render pass itself always has a depth attachment (see CreateOffscreenRenderPass), it's just
    // untested/unwritten in that case.
    const bool depthEnabled = desc.depthFormat != RHIFormat::Unknown;
    VkPipelineDepthStencilStateCreateInfo depthStencil{VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO};
    depthStencil.depthTestEnable = depthEnabled ? VK_TRUE : VK_FALSE;
    depthStencil.depthWriteEnable = depthEnabled ? VK_TRUE : VK_FALSE;
    depthStencil.depthCompareOp = VK_COMPARE_OP_LESS;

    VkPipelineColorBlendAttachmentState colorBlendAttachment{};
    colorBlendAttachment.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT |
                                           VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;
    colorBlendAttachment.blendEnable = VK_FALSE; // standard opaque blend state

    VkPipelineColorBlendStateCreateInfo colorBlending{VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO};
    colorBlending.logicOpEnable = VK_FALSE;
    colorBlending.attachmentCount = 1;
    colorBlending.pAttachments = &colorBlendAttachment;

    VkDynamicState dynamicStates[] = { VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR };
    VkPipelineDynamicStateCreateInfo dynamicState{VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO};
    dynamicState.dynamicStateCount = static_cast<uint32_t>(std::size(dynamicStates));
    dynamicState.pDynamicStates = dynamicStates;

    auto pipelineState = MakeRef<VulkanPipelineState>();

    // One descriptor set (the shared m_UboSetLayout: a single MVP uniform buffer at binding 0).
    VkPipelineLayoutCreateInfo layoutInfo{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
    layoutInfo.setLayoutCount = 1;
    layoutInfo.pSetLayouts = &m_UboSetLayout;
    WF_VK_CHECK(vkCreatePipelineLayout(m_Device, &layoutInfo, nullptr, &pipelineState->layout));

    // The render pass only needs to be *compatible* with what BeginRenderPass will actually use
    // (see CreateOffscreenRenderPass) - it doesn't need to stay alive past pipeline creation.
    VkRenderPass tempRenderPass = CreateOffscreenRenderPass(m_Device, kOffscreenColorFormat, kOffscreenDepthFormat);

    VkGraphicsPipelineCreateInfo pipelineInfo{VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO};
    pipelineInfo.stageCount = static_cast<uint32_t>(std::size(stages));
    pipelineInfo.pStages = stages;
    pipelineInfo.pVertexInputState = &vertexInputInfo;
    pipelineInfo.pInputAssemblyState = &inputAssembly;
    pipelineInfo.pViewportState = &viewportState;
    pipelineInfo.pRasterizationState = &rasterizer;
    pipelineInfo.pMultisampleState = &multisampling;
    pipelineInfo.pDepthStencilState = &depthStencil;
    pipelineInfo.pColorBlendState = &colorBlending;
    pipelineInfo.pDynamicState = &dynamicState;
    pipelineInfo.layout = pipelineState->layout;
    pipelineInfo.renderPass = tempRenderPass;
    pipelineInfo.subpass = 0;

    WF_VK_CHECK(vkCreateGraphicsPipelines(m_Device, VK_NULL_HANDLE, 1, &pipelineInfo, nullptr, &pipelineState->pipeline));

    vkDestroyRenderPass(m_Device, tempRenderPass, nullptr);
    vkDestroyShaderModule(m_Device, vertModule, nullptr);
    vkDestroyShaderModule(m_Device, fragModule, nullptr);

    WF_CORE_INFO("Created Vulkan graphics pipeline ({0} vertex attributes)", attributes.size());
    return pipelineState;
}

void VulkanRenderDevice::CreateDepthResourcesForTexture(VulkanTexture& texture, uint32_t width, uint32_t height) {
    VkImageCreateInfo imageInfo{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
    imageInfo.imageType = VK_IMAGE_TYPE_2D;
    imageInfo.extent = { width, height, 1 };
    imageInfo.mipLevels = 1;
    imageInfo.arrayLayers = 1;
    imageInfo.format = kOffscreenDepthFormat;
    imageInfo.tiling = VK_IMAGE_TILING_OPTIMAL;
    imageInfo.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    imageInfo.usage = VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT;
    imageInfo.samples = VK_SAMPLE_COUNT_1_BIT;
    imageInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
    WF_VK_CHECK(vkCreateImage(m_Device, &imageInfo, nullptr, &texture.depthImage));

    VkMemoryRequirements memRequirements;
    vkGetImageMemoryRequirements(m_Device, texture.depthImage, &memRequirements);

    VkMemoryAllocateInfo allocInfo{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
    allocInfo.allocationSize = memRequirements.size;
    allocInfo.memoryTypeIndex = FindMemoryType(memRequirements.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
    WF_VK_CHECK(vkAllocateMemory(m_Device, &allocInfo, nullptr, &texture.depthMemory));
    WF_VK_CHECK(vkBindImageMemory(m_Device, texture.depthImage, texture.depthMemory, 0));

    VkImageViewCreateInfo viewInfo{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
    viewInfo.image = texture.depthImage;
    viewInfo.viewType = VK_IMAGE_VIEW_TYPE_2D;
    viewInfo.format = kOffscreenDepthFormat;
    viewInfo.subresourceRange.aspectMask = VK_IMAGE_ASPECT_DEPTH_BIT;
    viewInfo.subresourceRange.levelCount = 1;
    viewInfo.subresourceRange.layerCount = 1;
    WF_VK_CHECK(vkCreateImageView(m_Device, &viewInfo, nullptr, &texture.depthView));
}

void VulkanRenderDevice::DestroyDepthResourcesForTexture(VulkanTexture& texture) {
    if (texture.depthView != VK_NULL_HANDLE) vkDestroyImageView(m_Device, texture.depthView, nullptr);
    if (texture.depthImage != VK_NULL_HANDLE) vkDestroyImage(m_Device, texture.depthImage, nullptr);
    if (texture.depthMemory != VK_NULL_HANDLE) vkFreeMemory(m_Device, texture.depthMemory, nullptr);
    texture.depthView = VK_NULL_HANDLE;
    texture.depthImage = VK_NULL_HANDLE;
    texture.depthMemory = VK_NULL_HANDLE;
}

Ref<ITexture> VulkanRenderDevice::CreateRenderTarget(uint32_t width, uint32_t height) {
    auto texture = MakeRef<VulkanTexture>();
    texture->format = RHIFormat::BGRA8_UNORM; // matches kOffscreenColorFormat

    // --- Image + device-local memory ---
    VkImageCreateInfo imageInfo{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
    imageInfo.imageType = VK_IMAGE_TYPE_2D;
    imageInfo.extent = { width, height, 1 };
    imageInfo.mipLevels = 1;
    imageInfo.arrayLayers = 1;
    imageInfo.format = kOffscreenColorFormat;
    imageInfo.tiling = VK_IMAGE_TILING_OPTIMAL;
    imageInfo.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    imageInfo.usage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT;
    imageInfo.samples = VK_SAMPLE_COUNT_1_BIT;
    imageInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
    WF_VK_CHECK(vkCreateImage(m_Device, &imageInfo, nullptr, &texture->image));

    VkMemoryRequirements memRequirements;
    vkGetImageMemoryRequirements(m_Device, texture->image, &memRequirements);

    VkMemoryAllocateInfo allocInfo{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
    allocInfo.allocationSize = memRequirements.size;
    allocInfo.memoryTypeIndex = FindMemoryType(memRequirements.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
    WF_VK_CHECK(vkAllocateMemory(m_Device, &allocInfo, nullptr, &texture->memory));
    WF_VK_CHECK(vkBindImageMemory(m_Device, texture->image, texture->memory, 0));

    // --- View ---
    VkImageViewCreateInfo viewInfo{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
    viewInfo.image = texture->image;
    viewInfo.viewType = VK_IMAGE_VIEW_TYPE_2D;
    viewInfo.format = kOffscreenColorFormat;
    viewInfo.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    viewInfo.subresourceRange.levelCount = 1;
    viewInfo.subresourceRange.layerCount = 1;
    WF_VK_CHECK(vkCreateImageView(m_Device, &viewInfo, nullptr, &texture->view));

    // --- Paired depth buffer ---
    CreateDepthResourcesForTexture(*texture, width, height);

    // --- Render pass + framebuffer ---
    texture->renderPass = CreateOffscreenRenderPass(m_Device, kOffscreenColorFormat, kOffscreenDepthFormat);

    VkImageView fbAttachments[] = { texture->view, texture->depthView };
    VkFramebufferCreateInfo fbInfo{VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO};
    fbInfo.renderPass = texture->renderPass;
    fbInfo.attachmentCount = static_cast<uint32_t>(std::size(fbAttachments));
    fbInfo.pAttachments = fbAttachments;
    fbInfo.width = width;
    fbInfo.height = height;
    fbInfo.layers = 1;
    WF_VK_CHECK(vkCreateFramebuffer(m_Device, &fbInfo, nullptr, &texture->framebuffer));

    // --- Sampler ---
    VkSamplerCreateInfo samplerInfo{VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO};
    samplerInfo.magFilter = VK_FILTER_LINEAR;
    samplerInfo.minFilter = VK_FILTER_LINEAR;
    samplerInfo.addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    samplerInfo.addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    samplerInfo.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    samplerInfo.mipmapMode = VK_SAMPLER_MIPMAP_MODE_LINEAR;
    samplerInfo.minLod = 0.0f;
    samplerInfo.maxLod = 1.0f;
    WF_VK_CHECK(vkCreateSampler(m_Device, &samplerInfo, nullptr, &texture->sampler));

    texture->width = width;
    texture->height = height;
    texture->currentLayout = VK_IMAGE_LAYOUT_UNDEFINED;

    // Register with ImGui so it can be displayed via ImGui::Image(GetImGuiTextureID(target), ...).
    // Recent imgui_impl_vulkan versions ignore the VkSampler argument of this legacy overload and
    // use their own internal default sampler; kept here for clarity/forward-compat with older SDKs.
    texture->imguiDescriptorSet = ImGui_ImplVulkan_AddTexture(texture->sampler, texture->view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);

    WF_CORE_INFO("Created Vulkan render target {0}x{1}", width, height);
    return texture;
}

void VulkanRenderDevice::ResizeRenderTarget(const Ref<ITexture>& target, uint32_t width, uint32_t height) {
    auto* tex = static_cast<VulkanTexture*>(target.get());
    if (tex->width == width && tex->height == height) {
        return;
    }

    vkDeviceWaitIdle(m_Device);

    if (tex->imguiDescriptorSet != VK_NULL_HANDLE) {
        ImGui_ImplVulkan_RemoveTexture(tex->imguiDescriptorSet);
        tex->imguiDescriptorSet = VK_NULL_HANDLE;
    }
    if (tex->sampler != VK_NULL_HANDLE) vkDestroySampler(m_Device, tex->sampler, nullptr);
    if (tex->framebuffer != VK_NULL_HANDLE) vkDestroyFramebuffer(m_Device, tex->framebuffer, nullptr);
    if (tex->renderPass != VK_NULL_HANDLE) vkDestroyRenderPass(m_Device, tex->renderPass, nullptr);
    if (tex->view != VK_NULL_HANDLE) vkDestroyImageView(m_Device, tex->view, nullptr);
    if (tex->image != VK_NULL_HANDLE) vkDestroyImage(m_Device, tex->image, nullptr);
    if (tex->memory != VK_NULL_HANDLE) vkFreeMemory(m_Device, tex->memory, nullptr);
    DestroyDepthResourcesForTexture(*tex);

    tex->image = VK_NULL_HANDLE;
    tex->memory = VK_NULL_HANDLE;
    tex->view = VK_NULL_HANDLE;
    tex->framebuffer = VK_NULL_HANDLE;
    tex->renderPass = VK_NULL_HANDLE;
    tex->sampler = VK_NULL_HANDLE;

    // Reuse CreateRenderTarget's logic to rebuild the GPU objects, then move the fresh handles
    // into the existing VulkanTexture so callers holding the original Ref<ITexture> keep seeing
    // the up-to-date resource (VulkanTexture has no destructor freeing GPU state, so letting
    // `fresh` fall out of scope here is safe - its handles have already been copied out).
    Ref<ITexture> fresh = CreateRenderTarget(width, height);
    auto* freshTex = static_cast<VulkanTexture*>(fresh.get());

    tex->image = freshTex->image;
    tex->memory = freshTex->memory;
    tex->view = freshTex->view;
    tex->framebuffer = freshTex->framebuffer;
    tex->renderPass = freshTex->renderPass;
    tex->sampler = freshTex->sampler;
    tex->imguiDescriptorSet = freshTex->imguiDescriptorSet;
    tex->currentLayout = freshTex->currentLayout;
    tex->depthImage = freshTex->depthImage;
    tex->depthMemory = freshTex->depthMemory;
    tex->depthView = freshTex->depthView;
    tex->width = width;
    tex->height = height;

    WF_CORE_INFO("Resized Vulkan render target to {0}x{1}", width, height);
}

void VulkanRenderDevice::BeginRenderPass(const Ref<ITexture>& target, const RHIClearColor& clearColor) {
    auto* tex = static_cast<VulkanTexture*>(target.get());
    VkCommandBuffer cmd = m_CommandList.cmdBuffer;

    VkClearValue clearValues[2]{};
    clearValues[0].color = { clearColor.r, clearColor.g, clearColor.b, clearColor.a };
    clearValues[1].depthStencil = { 1.0f, 0 };

    VkRenderPassBeginInfo beginInfo{VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO};
    beginInfo.renderPass = tex->renderPass;
    beginInfo.framebuffer = tex->framebuffer;
    beginInfo.renderArea.offset = { 0, 0 };
    beginInfo.renderArea.extent = { tex->width, tex->height };
    beginInfo.clearValueCount = static_cast<uint32_t>(std::size(clearValues));
    beginInfo.pClearValues = clearValues;

    vkCmdBeginRenderPass(cmd, &beginInfo, VK_SUBPASS_CONTENTS_INLINE);

    VkViewport viewport{};
    viewport.x = 0.0f;
    viewport.y = 0.0f;
    viewport.width = static_cast<float>(tex->width);
    viewport.height = static_cast<float>(tex->height);
    viewport.minDepth = 0.0f;
    viewport.maxDepth = 1.0f;
    vkCmdSetViewport(cmd, 0, 1, &viewport);

    VkRect2D scissor{};
    scissor.offset = { 0, 0 };
    scissor.extent = { tex->width, tex->height };
    vkCmdSetScissor(cmd, 0, 1, &scissor);

    tex->currentLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
}

void VulkanRenderDevice::EndRenderPass(const Ref<ITexture>& target) {
    auto* tex = static_cast<VulkanTexture*>(target.get());
    vkCmdEndRenderPass(m_CommandList.cmdBuffer);
    // The render pass's finalLayout = SHADER_READ_ONLY_OPTIMAL performs the transition automatically.
    tex->currentLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
}

} // namespace WireFrame
