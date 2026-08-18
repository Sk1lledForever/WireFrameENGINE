#include "WireFrame/RHI/RHIFactory.h"
#include "WireFrame/Core/Log.h"

#ifdef WIREFRAME_ENABLE_D3D12
    #include "RHI/D3D12/D3D12RenderDevice.h"
#endif

#ifdef WIREFRAME_ENABLE_VULKAN
    #include "RHI/Vulkan/VulkanRenderDevice.h"
#endif

namespace WireFrame {

Ref<IRenderDevice> CreateRenderDevice(GraphicsAPI api) {
    switch (api) {
        case GraphicsAPI::D3D12:
#ifdef WIREFRAME_ENABLE_D3D12
            WF_CORE_INFO("Creating D3D12 render device");
            return MakeRef<D3D12RenderDevice>();
#else
            WF_CORE_ERROR("D3D12 backend was not compiled in (WIREFRAME_ENABLE_D3D12=OFF)");
            return nullptr;
#endif
        case GraphicsAPI::Vulkan:
#ifdef WIREFRAME_ENABLE_VULKAN
            WF_CORE_INFO("Creating Vulkan render device");
            return MakeRef<VulkanRenderDevice>();
#else
            WF_CORE_ERROR("Vulkan backend was not compiled in (WIREFRAME_ENABLE_VULKAN=OFF)");
            return nullptr;
#endif
    }
    return nullptr;
}

} // namespace WireFrame
