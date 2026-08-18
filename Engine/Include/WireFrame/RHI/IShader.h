#pragma once

#include "WireFrame/RHI/RHITypes.h"

namespace WireFrame {

class IShader {
public:
    virtual ~IShader() = default;

    virtual ShaderStage GetStage() const = 0;
};

} // namespace WireFrame
