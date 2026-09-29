// VulkanRenderDevice.cpp - instance/device/swapchain lifecycle, per-frame begin/end, and the
// small standalone Vulkan helpers (memory type lookup, buffer creation, one-shot command buffers).
// Resource creation (shaders/buffers/pipelines/render targets) lives in VulkanResources.cpp,
// the Dear ImGui glue lives in VulkanImGuiBackend.cpp, and ICommandList lives in VulkanCommandList.cpp.

#include "RHI/Vulkan/VulkanRenderDevice.h"

#include <imgui.h>
#include <imgui_impl_vulkan.h>

#include <GLFW/glfw3.h>

#include <algorithm>
#include <cstring>
#include <iterator>
#include <string>
#include <vector>

namespace WireFrame {

namespace {

constexpr const char* kValidationLayerName = "VK_LAYER_KHRONOS_validation";

// Spelled out rather than using the VK_KHR_PORTABILITY_* macros so this compiles against older
// Vulkan headers too. Both are only present on non-conformant "portability" implementations -
// in practice MoltenVK on macOS.
constexpr const char* kPortabilityEnumerationExtName = "VK_KHR_portability_enumeration";
constexpr const char* kPortabilitySubsetExtName = "VK_KHR_portability_subset";

bool IsInstanceExtensionAvailable(const char* name) {
    uint32_t count = 0;
    vkEnumerateInstanceExtensionProperties(nullptr, &count, nullptr);
    std::vector<VkExtensionProperties> exts(count);
    vkEnumerateInstanceExtensionProperties(nullptr, &count, exts.data());
    return std::any_of(exts.begin(), exts.end(), [name](const VkExtensionProperties& e) {
        return std::strcmp(e.extensionName, name) == 0;
    });
}

bool IsDeviceExtensionAvailable(VkPhysicalDevice device, const char* name) {
    uint32_t count = 0;
    vkEnumerateDeviceExtensionProperties(device, nullptr, &count, nullptr);
    std::vector<VkExtensionProperties> exts(count);
    vkEnumerateDeviceExtensionProperties(device, nullptr, &count, exts.data());
    return std::any_of(exts.begin(), exts.end(), [name](const VkExtensionProperties& e) {
        return std::strcmp(e.extensionName, name) == 0;
    });
}

bool CheckValidationLayerSupport() {
    uint32_t layerCount = 0;
    vkEnumerateInstanceLayerProperties(&layerCount, nullptr);
    std::vector<VkLayerProperties> layers(layerCount);
    vkEnumerateInstanceLayerProperties(&layerCount, layers.data());

    return std::any_of(layers.begin(), layers.end(), [](const VkLayerProperties& layer) {
        return std::strcmp(layer.layerName, kValidationLayerName) == 0;
    });
}

VKAPI_ATTR VkBool32 VKAPI_CALL DebugCallback(
    VkDebugUtilsMessageSeverityFlagBitsEXT severity,
    VkDebugUtilsMessageTypeFlagsEXT /*type*/,
    const VkDebugUtilsMessengerCallbackDataEXT* callbackData,
    void* /*userData*/) {
    if (severity & VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT) {
        WF_CORE_ERROR("[Vulkan] {0}", callbackData->pMessage);
    } else if (severity & VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT) {
        WF_CORE_WARN("[Vulkan] {0}", callbackData->pMessage);
    } else {
        WF_CORE_TRACE("[Vulkan] {0}", callbackData->pMessage);
    }
    return VK_FALSE;
}

VkResult CreateDebugUtilsMessengerEXT(VkInstance instance, const VkDebugUtilsMessengerCreateInfoEXT* createInfo,
                                       const VkAllocationCallbacks* allocator, VkDebugUtilsMessengerEXT* outMessenger) {
    auto func = reinterpret_cast<PFN_vkCreateDebugUtilsMessengerEXT>(
        vkGetInstanceProcAddr(instance, "vkCreateDebugUtilsMessengerEXT"));
    if (func) {
        return func(instance, createInfo, allocator, outMessenger);
    }
    return VK_ERROR_EXTENSION_NOT_PRESENT;
}

void DestroyDebugUtilsMessengerEXT(VkInstance instance, VkDebugUtilsMessengerEXT messenger,
                                    const VkAllocationCallbacks* allocator) {
    auto func = reinterpret_cast<PFN_vkDestroyDebugUtilsMessengerEXT>(
        vkGetInstanceProcAddr(instance, "vkDestroyDebugUtilsMessengerEXT"));
    if (func) {
        func(instance, messenger, allocator);
    }
}

// Picks a physical device with a queue family that supports both graphics and presenting to
// `surface` (a combined graphics+present queue - true on essentially all desktop GPUs/drivers),
// preferring a discrete GPU. Returns false if none qualify.
bool SelectPhysicalDevice(VkInstance instance, VkSurfaceKHR surface, VkPhysicalDevice& outDevice, uint32_t& outQueueFamily) {
    uint32_t deviceCount = 0;
    vkEnumeratePhysicalDevices(instance, &deviceCount, nullptr);
    if (deviceCount == 0) {
        return false;
    }

    std::vector<VkPhysicalDevice> devices(deviceCount);
    vkEnumeratePhysicalDevices(instance, &deviceCount, devices.data());

    VkPhysicalDevice bestDevice = VK_NULL_HANDLE;
    uint32_t bestQueueFamily = UINT32_MAX;
    int bestScore = -1;
    std::string bestName;

    for (VkPhysicalDevice device : devices) {
        uint32_t queueFamilyCount = 0;
        vkGetPhysicalDeviceQueueFamilyProperties(device, &queueFamilyCount, nullptr);
        std::vector<VkQueueFamilyProperties> queueFamilies(queueFamilyCount);
        vkGetPhysicalDeviceQueueFamilyProperties(device, &queueFamilyCount, queueFamilies.data());

        uint32_t chosenFamily = UINT32_MAX;
        for (uint32_t i = 0; i < queueFamilyCount; ++i) {
            if (!(queueFamilies[i].queueFlags & VK_QUEUE_GRAPHICS_BIT)) {
                continue;
            }
            VkBool32 presentSupport = VK_FALSE;
            vkGetPhysicalDeviceSurfaceSupportKHR(device, i, surface, &presentSupport);
            if (presentSupport) {
                chosenFamily = i;
                break;
            }
        }
        if (chosenFamily == UINT32_MAX) {
            continue;
        }

        if (!IsDeviceExtensionAvailable(device, VK_KHR_SWAPCHAIN_EXTENSION_NAME)) {
            continue;
        }

        VkPhysicalDeviceProperties props;
        vkGetPhysicalDeviceProperties(device, &props);
        int score = 1;
        if (props.deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU) {
            score = 100;
        } else if (props.deviceType == VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU) {
            score = 50;
        }

        if (score > bestScore) {
            bestScore = score;
            bestDevice = device;
            bestQueueFamily = chosenFamily;
            bestName = props.deviceName;
        }
    }

    if (bestDevice == VK_NULL_HANDLE) {
        return false;
    }

    outDevice = bestDevice;
    outQueueFamily = bestQueueFamily;
    WF_CORE_INFO("Selected Vulkan physical device: {0}", bestName);
    return true;
}

} // namespace

void VulkanRenderDevice::Init(void* nativeWindowHandle, uint32_t width, uint32_t height) {
    m_Window = static_cast<GLFWwindow*>(nativeWindowHandle);
    m_Width = width;
    m_Height = height;

    // --- Instance -----------------------------------------------------------
    uint32_t instanceApiVersion = VK_API_VERSION_1_0;
    WF_VK_CHECK(vkEnumerateInstanceVersion(&instanceApiVersion));
    uint32_t apiVersion = VK_API_VERSION_1_0;
    if (instanceApiVersion >= VK_API_VERSION_1_3) {
        apiVersion = VK_API_VERSION_1_3;
    } else if (instanceApiVersion >= VK_API_VERSION_1_2) {
        apiVersion = VK_API_VERSION_1_2;
    } else {
        apiVersion = instanceApiVersion;
    }

    VkApplicationInfo appInfo{VK_STRUCTURE_TYPE_APPLICATION_INFO};
    appInfo.pApplicationName = "WireFrame";
    appInfo.applicationVersion = VK_MAKE_VERSION(1, 0, 0);
    appInfo.pEngineName = "WireFrame";
    appInfo.engineVersion = VK_MAKE_VERSION(1, 0, 0);
    appInfo.apiVersion = apiVersion;

    // GLFW knows which surface extensions this platform needs (VK_KHR_win32_surface on Windows,
    // VK_EXT_metal_surface on macOS, xlib/xcb/wayland on Linux) - always includes VK_KHR_surface.
    uint32_t glfwExtensionCount = 0;
    const char** glfwExtensions = glfwGetRequiredInstanceExtensions(&glfwExtensionCount);
    if (!glfwExtensions) {
        WF_CORE_CRITICAL("GLFW reports no Vulkan support (Vulkan loader not found?)");
        throw std::runtime_error("Vulkan is not available on this system");
    }
    std::vector<const char*> instanceExtensions(glfwExtensions, glfwExtensions + glfwExtensionCount);
    std::vector<const char*> enabledLayers;

    // MoltenVK is a "portability" implementation: since loader 1.3.216 it's only enumerated if the
    // app opts in via VK_KHR_portability_enumeration + the matching instance-create flag.
    VkInstanceCreateFlags instanceFlags = 0;
    if (IsInstanceExtensionAvailable(kPortabilityEnumerationExtName)) {
        instanceExtensions.push_back(kPortabilityEnumerationExtName);
        instanceFlags |= 0x00000001; // VK_INSTANCE_CREATE_ENUMERATE_PORTABILITY_BIT_KHR
    }

#ifdef WF_DEBUG
    instanceExtensions.push_back(VK_EXT_DEBUG_UTILS_EXTENSION_NAME);

    bool validationLayerAvailable = CheckValidationLayerSupport();
    if (validationLayerAvailable) {
        enabledLayers.push_back(kValidationLayerName);
        WF_CORE_INFO("Vulkan validation layer VK_LAYER_KHRONOS_validation is available - enabling it");
    } else {
        WF_CORE_WARN("Vulkan validation layer VK_LAYER_KHRONOS_validation not found - continuing without validation");
    }
#endif

    VkInstanceCreateInfo instanceInfo{VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO};
    instanceInfo.flags = instanceFlags;
    instanceInfo.pApplicationInfo = &appInfo;
    instanceInfo.enabledExtensionCount = static_cast<uint32_t>(instanceExtensions.size());
    instanceInfo.ppEnabledExtensionNames = instanceExtensions.data();
    instanceInfo.enabledLayerCount = static_cast<uint32_t>(enabledLayers.size());
    instanceInfo.ppEnabledLayerNames = enabledLayers.empty() ? nullptr : enabledLayers.data();

#ifdef WF_DEBUG
    VkDebugUtilsMessengerCreateInfoEXT debugCreateInfo{VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT};
    debugCreateInfo.messageSeverity = VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT |
                                       VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT;
    debugCreateInfo.messageType = VK_DEBUG_UTILS_MESSAGE_TYPE_GENERAL_BIT_EXT |
                                   VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT |
                                   VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT;
    debugCreateInfo.pfnUserCallback = DebugCallback;
    instanceInfo.pNext = &debugCreateInfo; // also catches vkCreateInstance/vkDestroyInstance messages
#endif

    WF_VK_CHECK(vkCreateInstance(&instanceInfo, nullptr, &m_Instance));
    WF_CORE_INFO("Vulkan instance created (requested API {0}.{1}.{2})",
                 VK_API_VERSION_MAJOR(apiVersion), VK_API_VERSION_MINOR(apiVersion), VK_API_VERSION_PATCH(apiVersion));

#ifdef WF_DEBUG
    VkResult debugResult = CreateDebugUtilsMessengerEXT(m_Instance, &debugCreateInfo, nullptr, &m_DebugMessenger);
    if (debugResult != VK_SUCCESS) {
        WF_CORE_WARN("Failed to create Vulkan debug messenger (VK_EXT_debug_utils unavailable?) - continuing without it");
        m_DebugMessenger = VK_NULL_HANDLE;
    }
#endif

    // --- Window surface (platform-specific creation handled by GLFW) ------------
    WF_VK_CHECK(glfwCreateWindowSurface(m_Instance, m_Window, nullptr, &m_Surface));

    // --- Physical device --------------------------------------------------------
    if (!SelectPhysicalDevice(m_Instance, m_Surface, m_PhysicalDevice, m_GraphicsQueueFamily)) {
        WF_CORE_CRITICAL("No suitable Vulkan physical device found (need a combined graphics+present queue and VK_KHR_swapchain)");
        throw std::runtime_error("No suitable Vulkan physical device found");
    }

    // --- Logical device + queue --------------------------------------------------
    float queuePriority = 1.0f;
    VkDeviceQueueCreateInfo queueCreateInfo{VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO};
    queueCreateInfo.queueFamilyIndex = m_GraphicsQueueFamily;
    queueCreateInfo.queueCount = 1;
    queueCreateInfo.pQueuePriorities = &queuePriority;

    std::vector<const char*> deviceExtensions = { VK_KHR_SWAPCHAIN_EXTENSION_NAME };
    // The spec requires enabling VK_KHR_portability_subset whenever a device exposes it (MoltenVK).
    if (IsDeviceExtensionAvailable(m_PhysicalDevice, kPortabilitySubsetExtName)) {
        deviceExtensions.push_back(kPortabilitySubsetExtName);
    }
    VkPhysicalDeviceFeatures deviceFeatures{};

    VkDeviceCreateInfo deviceInfo{VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO};
    deviceInfo.queueCreateInfoCount = 1;
    deviceInfo.pQueueCreateInfos = &queueCreateInfo;
    deviceInfo.pEnabledFeatures = &deviceFeatures;
    deviceInfo.enabledExtensionCount = static_cast<uint32_t>(deviceExtensions.size());
    deviceInfo.ppEnabledExtensionNames = deviceExtensions.data();
    // Device-level validation layers are deprecated since Vulkan 1.0 - only instance-level
    // layers (already enabled above, on m_Instance) do anything on current drivers/loaders.
    deviceInfo.enabledLayerCount = 0;
    deviceInfo.ppEnabledLayerNames = nullptr;

    WF_VK_CHECK(vkCreateDevice(m_PhysicalDevice, &deviceInfo, nullptr, &m_Device));
    vkGetDeviceQueue(m_Device, m_GraphicsQueueFamily, 0, &m_GraphicsQueue);

    // --- Swapchain, image views, render pass, framebuffers ------------------------
    CreateSwapChain(width, height);

    // --- Command pool + per-frame-in-flight command buffers ------------------------
    VkCommandPoolCreateInfo poolInfo{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};
    poolInfo.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
    poolInfo.queueFamilyIndex = m_GraphicsQueueFamily;
    WF_VK_CHECK(vkCreateCommandPool(m_Device, &poolInfo, nullptr, &m_CommandPool));

    VkCommandBufferAllocateInfo cmdAllocInfo{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
    cmdAllocInfo.commandPool = m_CommandPool;
    cmdAllocInfo.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    cmdAllocInfo.commandBufferCount = kFramesInFlight;
    WF_VK_CHECK(vkAllocateCommandBuffers(m_Device, &cmdAllocInfo, m_CommandBuffers.data()));

    // --- Per-frame-in-flight sync objects --------------------------------------
    VkSemaphoreCreateInfo semaphoreInfo{VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
    VkFenceCreateInfo fenceInfo{VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
    fenceInfo.flags = VK_FENCE_CREATE_SIGNALED_BIT;

    for (uint32_t i = 0; i < kFramesInFlight; ++i) {
        WF_VK_CHECK(vkCreateSemaphore(m_Device, &semaphoreInfo, nullptr, &m_ImageAvailableSemaphores[i]));
        WF_VK_CHECK(vkCreateSemaphore(m_Device, &semaphoreInfo, nullptr, &m_RenderFinishedSemaphores[i]));
        WF_VK_CHECK(vkCreateFence(m_Device, &fenceInfo, nullptr, &m_InFlightFences[i]));
    }

    // --- ImGui descriptor pool (classic imgui_impl_vulkan example sizing) --------
    VkDescriptorPoolSize poolSizes[] = {
        { VK_DESCRIPTOR_TYPE_SAMPLER, 1000 },
        { VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1000 },
        { VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, 1000 },
        { VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, 1000 },
        { VK_DESCRIPTOR_TYPE_UNIFORM_TEXEL_BUFFER, 1000 },
        { VK_DESCRIPTOR_TYPE_STORAGE_TEXEL_BUFFER, 1000 },
        { VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 1000 },
        { VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1000 },
        { VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC, 1000 },
        { VK_DESCRIPTOR_TYPE_STORAGE_BUFFER_DYNAMIC, 1000 },
        { VK_DESCRIPTOR_TYPE_INPUT_ATTACHMENT, 1000 },
    };
    VkDescriptorPoolCreateInfo imguiPoolInfo{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};
    imguiPoolInfo.flags = VK_DESCRIPTOR_POOL_CREATE_FREE_DESCRIPTOR_SET_BIT;
    imguiPoolInfo.maxSets = 1000 * static_cast<uint32_t>(std::size(poolSizes));
    imguiPoolInfo.poolSizeCount = static_cast<uint32_t>(std::size(poolSizes));
    imguiPoolInfo.pPoolSizes = poolSizes;
    WF_VK_CHECK(vkCreateDescriptorPool(m_Device, &imguiPoolInfo, nullptr, &m_ImGuiDescriptorPool));

    // --- Uniform buffer descriptor set layout + pool (one UBO at binding 0) -----
    // Every pipeline CreatePipeline() builds uses this same layout, and every uniform buffer
    // created via CreateUniformBuffer gets one descriptor set allocated against it.
    VkDescriptorSetLayoutBinding uboBinding{};
    uboBinding.binding = 0;
    uboBinding.descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
    uboBinding.descriptorCount = 1;
    // Not VK_SHADER_STAGE_ALL_GRAPHICS: that includes geometry/tessellation stages, which
    // MoltenVK doesn't support.
    uboBinding.stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT;

    VkDescriptorSetLayoutCreateInfo uboLayoutInfo{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
    uboLayoutInfo.bindingCount = 1;
    uboLayoutInfo.pBindings = &uboBinding;
    WF_VK_CHECK(vkCreateDescriptorSetLayout(m_Device, &uboLayoutInfo, nullptr, &m_UboSetLayout));

    VkDescriptorPoolSize uboPoolSize{ VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 256 };
    VkDescriptorPoolCreateInfo uboPoolInfo{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};
    uboPoolInfo.flags = VK_DESCRIPTOR_POOL_CREATE_FREE_DESCRIPTOR_SET_BIT;
    uboPoolInfo.maxSets = 256;
    uboPoolInfo.poolSizeCount = 1;
    uboPoolInfo.pPoolSizes = &uboPoolSize;
    WF_VK_CHECK(vkCreateDescriptorPool(m_Device, &uboPoolInfo, nullptr, &m_UboDescriptorPool));

    WF_CORE_INFO("VulkanRenderDevice initialized ({0}x{1})", width, height);
}

void VulkanRenderDevice::Shutdown() {
    if (m_Device != VK_NULL_HANDLE) {
        vkDeviceWaitIdle(m_Device);
    }

    if (m_ImGuiDescriptorPool != VK_NULL_HANDLE) {
        vkDestroyDescriptorPool(m_Device, m_ImGuiDescriptorPool, nullptr);
        m_ImGuiDescriptorPool = VK_NULL_HANDLE;
    }

    if (m_UboDescriptorPool != VK_NULL_HANDLE) {
        vkDestroyDescriptorPool(m_Device, m_UboDescriptorPool, nullptr);
        m_UboDescriptorPool = VK_NULL_HANDLE;
    }
    if (m_UboSetLayout != VK_NULL_HANDLE) {
        vkDestroyDescriptorSetLayout(m_Device, m_UboSetLayout, nullptr);
        m_UboSetLayout = VK_NULL_HANDLE;
    }

    for (uint32_t i = 0; i < kFramesInFlight; ++i) {
        if (m_InFlightFences[i] != VK_NULL_HANDLE) vkDestroyFence(m_Device, m_InFlightFences[i], nullptr);
        if (m_RenderFinishedSemaphores[i] != VK_NULL_HANDLE) vkDestroySemaphore(m_Device, m_RenderFinishedSemaphores[i], nullptr);
        if (m_ImageAvailableSemaphores[i] != VK_NULL_HANDLE) vkDestroySemaphore(m_Device, m_ImageAvailableSemaphores[i], nullptr);
    }

    if (m_CommandPool != VK_NULL_HANDLE) {
        vkDestroyCommandPool(m_Device, m_CommandPool, nullptr);
        m_CommandPool = VK_NULL_HANDLE;
    }

    DestroySwapChain();

    if (m_Device != VK_NULL_HANDLE) {
        vkDestroyDevice(m_Device, nullptr);
        m_Device = VK_NULL_HANDLE;
    }

#ifdef WF_DEBUG
    if (m_DebugMessenger != VK_NULL_HANDLE) {
        DestroyDebugUtilsMessengerEXT(m_Instance, m_DebugMessenger, nullptr);
        m_DebugMessenger = VK_NULL_HANDLE;
    }
#endif

    if (m_Surface != VK_NULL_HANDLE) {
        vkDestroySurfaceKHR(m_Instance, m_Surface, nullptr);
        m_Surface = VK_NULL_HANDLE;
    }

    if (m_Instance != VK_NULL_HANDLE) {
        vkDestroyInstance(m_Instance, nullptr);
        m_Instance = VK_NULL_HANDLE;
    }

    WF_CORE_INFO("VulkanRenderDevice shut down");
}

void VulkanRenderDevice::OnResize(uint32_t width, uint32_t height) {
    if (width == 0 || height == 0) {
        // Minimized (or zero-sized) window - remember the size but don't touch the swapchain
        // until it becomes valid again (vkCreateSwapchainKHR disallows zero extents).
        m_Width = width;
        m_Height = height;
        return;
    }

    vkDeviceWaitIdle(m_Device);

    DestroySwapChain();
    CreateSwapChain(width, height);

    m_Width = width;
    m_Height = height;

    if (m_ImGuiInitialized) {
        // CreateSwapChain() just produced a brand new m_SwapChainRenderPass handle. ImGui's
        // main-viewport pipeline was built against the old one at InitImGuiBackend() time (or a
        // previous resize) and is now stale, so rebuild it against the new render pass.
        ImGui_ImplVulkan_SetMinImageCount(std::max<uint32_t>(2, static_cast<uint32_t>(m_SwapChainImages.size())));

        ImGui_ImplVulkan_PipelineInfo pipelineInfo{};
        pipelineInfo.RenderPass = m_SwapChainRenderPass;
        pipelineInfo.Subpass = 0;
        pipelineInfo.MSAASamples = VK_SAMPLE_COUNT_1_BIT;
        ImGui_ImplVulkan_CreateMainPipeline(&pipelineInfo);
    }

    WF_CORE_INFO("Vulkan swapchain resized to {0}x{1}", width, height);
}

void VulkanRenderDevice::CreateSwapChain(uint32_t width, uint32_t height) {
    VkSurfaceCapabilitiesKHR capabilities;
    WF_VK_CHECK(vkGetPhysicalDeviceSurfaceCapabilitiesKHR(m_PhysicalDevice, m_Surface, &capabilities));

    uint32_t formatCount = 0;
    vkGetPhysicalDeviceSurfaceFormatsKHR(m_PhysicalDevice, m_Surface, &formatCount, nullptr);
    std::vector<VkSurfaceFormatKHR> formats(formatCount);
    vkGetPhysicalDeviceSurfaceFormatsKHR(m_PhysicalDevice, m_Surface, &formatCount, formats.data());

    VkSurfaceFormatKHR chosenFormat = formats[0];
    for (const auto& fmt : formats) {
        if (fmt.format == VK_FORMAT_B8G8R8A8_UNORM && fmt.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR) {
            chosenFormat = fmt;
            break;
        }
    }
    m_SwapChainFormat = chosenFormat.format;

    // FIFO is guaranteed to be supported and gives us vsync.
    VkPresentModeKHR presentMode = VK_PRESENT_MODE_FIFO_KHR;

    VkExtent2D extent;
    if (capabilities.currentExtent.width != UINT32_MAX) {
        extent = capabilities.currentExtent;
    } else {
        extent.width = std::clamp(width, capabilities.minImageExtent.width, capabilities.maxImageExtent.width);
        extent.height = std::clamp(height, capabilities.minImageExtent.height, capabilities.maxImageExtent.height);
    }
    m_SwapChainExtent = extent;

    uint32_t imageCount = std::max(capabilities.minImageCount, kFramesInFlight);
    if (capabilities.maxImageCount > 0 && imageCount > capabilities.maxImageCount) {
        imageCount = capabilities.maxImageCount;
    }

    VkSwapchainCreateInfoKHR swapchainInfo{VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR};
    swapchainInfo.surface = m_Surface;
    swapchainInfo.minImageCount = imageCount;
    swapchainInfo.imageFormat = chosenFormat.format;
    swapchainInfo.imageColorSpace = chosenFormat.colorSpace;
    swapchainInfo.imageExtent = extent;
    swapchainInfo.imageArrayLayers = 1;
    swapchainInfo.imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
    swapchainInfo.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
    swapchainInfo.preTransform = capabilities.currentTransform;
    swapchainInfo.compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
    swapchainInfo.presentMode = presentMode;
    swapchainInfo.clipped = VK_TRUE;
    swapchainInfo.oldSwapchain = VK_NULL_HANDLE;

    WF_VK_CHECK(vkCreateSwapchainKHR(m_Device, &swapchainInfo, nullptr, &m_SwapChain));

    uint32_t actualImageCount = 0;
    vkGetSwapchainImagesKHR(m_Device, m_SwapChain, &actualImageCount, nullptr);
    m_SwapChainImages.resize(actualImageCount);
    vkGetSwapchainImagesKHR(m_Device, m_SwapChain, &actualImageCount, m_SwapChainImages.data());

    m_SwapChainImageViews.resize(actualImageCount);
    for (uint32_t i = 0; i < actualImageCount; ++i) {
        VkImageViewCreateInfo viewInfo{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
        viewInfo.image = m_SwapChainImages[i];
        viewInfo.viewType = VK_IMAGE_VIEW_TYPE_2D;
        viewInfo.format = m_SwapChainFormat;
        viewInfo.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
        viewInfo.subresourceRange.levelCount = 1;
        viewInfo.subresourceRange.layerCount = 1;
        WF_VK_CHECK(vkCreateImageView(m_Device, &viewInfo, nullptr, &m_SwapChainImageViews[i]));
    }

    // Swapchain render pass: clears to a dark grey each frame and presents. Only ImGui draws
    // into it (see RenderImGuiDrawData) - the app's own scene rendering goes through the
    // separate offscreen render-target render pass (BeginRenderPass/EndRenderPass).
    VkAttachmentDescription colorAttachment{};
    colorAttachment.format = m_SwapChainFormat;
    colorAttachment.samples = VK_SAMPLE_COUNT_1_BIT;
    colorAttachment.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
    colorAttachment.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    colorAttachment.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
    colorAttachment.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    colorAttachment.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    colorAttachment.finalLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;

    VkAttachmentReference colorRef{};
    colorRef.attachment = 0;
    colorRef.layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;

    VkSubpassDescription subpass{};
    subpass.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
    subpass.colorAttachmentCount = 1;
    subpass.pColorAttachments = &colorRef;

    VkSubpassDependency dependency{};
    dependency.srcSubpass = VK_SUBPASS_EXTERNAL;
    dependency.dstSubpass = 0;
    dependency.srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    dependency.srcAccessMask = 0;
    dependency.dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    dependency.dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;

    VkRenderPassCreateInfo renderPassInfo{VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO};
    renderPassInfo.attachmentCount = 1;
    renderPassInfo.pAttachments = &colorAttachment;
    renderPassInfo.subpassCount = 1;
    renderPassInfo.pSubpasses = &subpass;
    renderPassInfo.dependencyCount = 1;
    renderPassInfo.pDependencies = &dependency;

    WF_VK_CHECK(vkCreateRenderPass(m_Device, &renderPassInfo, nullptr, &m_SwapChainRenderPass));

    m_SwapChainFramebuffers.resize(actualImageCount);
    for (uint32_t i = 0; i < actualImageCount; ++i) {
        VkFramebufferCreateInfo fbInfo{VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO};
        fbInfo.renderPass = m_SwapChainRenderPass;
        fbInfo.attachmentCount = 1;
        fbInfo.pAttachments = &m_SwapChainImageViews[i];
        fbInfo.width = extent.width;
        fbInfo.height = extent.height;
        fbInfo.layers = 1;
        WF_VK_CHECK(vkCreateFramebuffer(m_Device, &fbInfo, nullptr, &m_SwapChainFramebuffers[i]));
    }

    WF_CORE_INFO("Vulkan swapchain created: {0}x{1}, {2} images, format={3}",
                 extent.width, extent.height, actualImageCount, static_cast<int>(m_SwapChainFormat));
}

void VulkanRenderDevice::DestroySwapChain() {
    for (VkFramebuffer framebuffer : m_SwapChainFramebuffers) {
        if (framebuffer != VK_NULL_HANDLE) vkDestroyFramebuffer(m_Device, framebuffer, nullptr);
    }
    m_SwapChainFramebuffers.clear();

    if (m_SwapChainRenderPass != VK_NULL_HANDLE) {
        vkDestroyRenderPass(m_Device, m_SwapChainRenderPass, nullptr);
        m_SwapChainRenderPass = VK_NULL_HANDLE;
    }

    for (VkImageView view : m_SwapChainImageViews) {
        if (view != VK_NULL_HANDLE) vkDestroyImageView(m_Device, view, nullptr);
    }
    m_SwapChainImageViews.clear();

    m_SwapChainImages.clear(); // owned by the swapchain itself, not individually destroyed

    if (m_SwapChain != VK_NULL_HANDLE) {
        vkDestroySwapchainKHR(m_Device, m_SwapChain, nullptr);
        m_SwapChain = VK_NULL_HANDLE;
    }
}

void VulkanRenderDevice::BeginFrame() {
    WF_VK_CHECK(vkWaitForFences(m_Device, 1, &m_InFlightFences[m_CurrentFrame], VK_TRUE, UINT64_MAX));

    VkResult result = vkAcquireNextImageKHR(m_Device, m_SwapChain, UINT64_MAX,
        m_ImageAvailableSemaphores[m_CurrentFrame], VK_NULL_HANDLE, &m_CurrentImageIndex);

    if (result == VK_ERROR_OUT_OF_DATE_KHR) {
        WF_CORE_WARN("Swapchain out of date on acquire - recreating");
        OnResize(m_Width, m_Height);
        result = vkAcquireNextImageKHR(m_Device, m_SwapChain, UINT64_MAX,
            m_ImageAvailableSemaphores[m_CurrentFrame], VK_NULL_HANDLE, &m_CurrentImageIndex);
    }
    if (result != VK_SUCCESS && result != VK_SUBOPTIMAL_KHR) {
        WF_CORE_ERROR("vkAcquireNextImageKHR failed: {0}", static_cast<int>(result));
        WF_VK_CHECK(result);
    }

    WF_VK_CHECK(vkResetFences(m_Device, 1, &m_InFlightFences[m_CurrentFrame]));

    VkCommandBuffer cmd = m_CommandBuffers[m_CurrentFrame];
    WF_VK_CHECK(vkResetCommandBuffer(cmd, 0));

    VkCommandBufferBeginInfo beginInfo{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
    WF_VK_CHECK(vkBeginCommandBuffer(cmd, &beginInfo));

    m_CommandList.cmdBuffer = cmd;
}

void VulkanRenderDevice::EndFrame() {
    VkCommandBuffer cmd = m_CommandList.cmdBuffer;
    WF_VK_CHECK(vkEndCommandBuffer(cmd));

    VkSemaphore waitSemaphores[] = { m_ImageAvailableSemaphores[m_CurrentFrame] };
    VkPipelineStageFlags waitStages[] = { VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT };
    VkSemaphore signalSemaphores[] = { m_RenderFinishedSemaphores[m_CurrentFrame] };

    VkSubmitInfo submitInfo{VK_STRUCTURE_TYPE_SUBMIT_INFO};
    submitInfo.waitSemaphoreCount = 1;
    submitInfo.pWaitSemaphores = waitSemaphores;
    submitInfo.pWaitDstStageMask = waitStages;
    submitInfo.commandBufferCount = 1;
    submitInfo.pCommandBuffers = &cmd;
    submitInfo.signalSemaphoreCount = 1;
    submitInfo.pSignalSemaphores = signalSemaphores;

    WF_VK_CHECK(vkQueueSubmit(m_GraphicsQueue, 1, &submitInfo, m_InFlightFences[m_CurrentFrame]));

    VkPresentInfoKHR presentInfo{VK_STRUCTURE_TYPE_PRESENT_INFO_KHR};
    presentInfo.waitSemaphoreCount = 1;
    presentInfo.pWaitSemaphores = signalSemaphores;
    presentInfo.swapchainCount = 1;
    presentInfo.pSwapchains = &m_SwapChain;
    presentInfo.pImageIndices = &m_CurrentImageIndex;

    VkResult result = vkQueuePresentKHR(m_GraphicsQueue, &presentInfo);
    if (result == VK_ERROR_OUT_OF_DATE_KHR || result == VK_SUBOPTIMAL_KHR) {
        WF_CORE_WARN("Swapchain out of date/suboptimal on present - recreating");
        OnResize(m_Width, m_Height);
    } else if (result != VK_SUCCESS) {
        WF_VK_CHECK(result);
    }

    m_CurrentFrame = (m_CurrentFrame + 1) % kFramesInFlight;
}

uint32_t VulkanRenderDevice::FindMemoryType(uint32_t typeFilter, VkMemoryPropertyFlags properties) {
    VkPhysicalDeviceMemoryProperties memProperties;
    vkGetPhysicalDeviceMemoryProperties(m_PhysicalDevice, &memProperties);

    for (uint32_t i = 0; i < memProperties.memoryTypeCount; ++i) {
        if ((typeFilter & (1u << i)) && (memProperties.memoryTypes[i].propertyFlags & properties) == properties) {
            return i;
        }
    }

    WF_CORE_CRITICAL("Failed to find a suitable Vulkan memory type (filter={0}, properties={1})", typeFilter, static_cast<uint32_t>(properties));
    throw std::runtime_error("Failed to find suitable Vulkan memory type");
}

void VulkanRenderDevice::CreateBufferInternal(VkDeviceSize size, VkBufferUsageFlags usage, VkMemoryPropertyFlags properties,
                                               VkBuffer& outBuffer, VkDeviceMemory& outMemory) {
    VkBufferCreateInfo bufferInfo{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};
    bufferInfo.size = size;
    bufferInfo.usage = usage;
    bufferInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
    WF_VK_CHECK(vkCreateBuffer(m_Device, &bufferInfo, nullptr, &outBuffer));

    VkMemoryRequirements memRequirements;
    vkGetBufferMemoryRequirements(m_Device, outBuffer, &memRequirements);

    VkMemoryAllocateInfo allocInfo{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
    allocInfo.allocationSize = memRequirements.size;
    allocInfo.memoryTypeIndex = FindMemoryType(memRequirements.memoryTypeBits, properties);

    WF_VK_CHECK(vkAllocateMemory(m_Device, &allocInfo, nullptr, &outMemory));
    WF_VK_CHECK(vkBindBufferMemory(m_Device, outBuffer, outMemory, 0));
}

VkCommandBuffer VulkanRenderDevice::BeginSingleTimeCommands() {
    VkCommandBufferAllocateInfo allocInfo{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
    allocInfo.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    allocInfo.commandPool = m_CommandPool;
    allocInfo.commandBufferCount = 1;

    VkCommandBuffer cmd = VK_NULL_HANDLE;
    WF_VK_CHECK(vkAllocateCommandBuffers(m_Device, &allocInfo, &cmd));

    VkCommandBufferBeginInfo beginInfo{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
    beginInfo.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    WF_VK_CHECK(vkBeginCommandBuffer(cmd, &beginInfo));

    return cmd;
}

void VulkanRenderDevice::EndSingleTimeCommands(VkCommandBuffer cmd) {
    WF_VK_CHECK(vkEndCommandBuffer(cmd));

    VkSubmitInfo submitInfo{VK_STRUCTURE_TYPE_SUBMIT_INFO};
    submitInfo.commandBufferCount = 1;
    submitInfo.pCommandBuffers = &cmd;

    WF_VK_CHECK(vkQueueSubmit(m_GraphicsQueue, 1, &submitInfo, VK_NULL_HANDLE));
    WF_VK_CHECK(vkQueueWaitIdle(m_GraphicsQueue));

    vkFreeCommandBuffers(m_Device, m_CommandPool, 1, &cmd);
}

} // namespace WireFrame
