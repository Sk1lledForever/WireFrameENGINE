#pragma once

#include "WireFrame/Core/Log.h"

#define VK_USE_PLATFORM_WIN32_KHR
#include <vulkan/vulkan.h>

#include <stdexcept>

namespace WireFrame {

inline void VulkanThrowIfFailed(VkResult result, const char* what) {
    if (result != VK_SUCCESS) {
        WF_CORE_CRITICAL("Vulkan call failed ({0}): {1}", static_cast<int>(result), what);
        throw std::runtime_error(what);
    }
}

#define WF_VK_CHECK(expr) ::WireFrame::VulkanThrowIfFailed((expr), #expr)

static constexpr uint32_t kFramesInFlight = 2;

} // namespace WireFrame
