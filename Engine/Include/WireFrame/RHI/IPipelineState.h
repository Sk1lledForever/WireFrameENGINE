#pragma once

namespace WireFrame {

// Compiled graphics pipeline: shaders + fixed-function state, ready to bind on a command list.
class IPipelineState {
public:
    virtual ~IPipelineState() = default;
};

} // namespace WireFrame
