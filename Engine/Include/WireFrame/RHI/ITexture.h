#pragma once

#include "WireFrame/RHI/RHITypes.h"
#include <cstdint>

namespace WireFrame {

// An offscreen render target the engine renders the 3D scene into. The Editor
// displays it inside the docked Viewport panel via IRenderDevice::GetImGuiTextureID.
class ITexture {
public:
    virtual ~ITexture() = default;

    virtual uint32_t GetWidth() const = 0;
    virtual uint32_t GetHeight() const = 0;
    virtual RHIFormat GetFormat() const = 0;
};

} // namespace WireFrame
