#pragma once

#include "WireFrame/Core/Base.h"
#include "WireFrame/RHI/RHITypes.h"
#include "WireFrame/RHI/IRenderDevice.h"

namespace WireFrame {

// Creates the concrete IRenderDevice for the requested API. Returns nullptr (and logs) if the
// backend wasn't compiled in (see WIREFRAME_ENABLE_D3D12 / WIREFRAME_ENABLE_VULKAN CMake options).
WF_API Ref<IRenderDevice> CreateRenderDevice(GraphicsAPI api);

} // namespace WireFrame
