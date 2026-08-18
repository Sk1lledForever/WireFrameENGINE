#pragma once

#include <cstdint>

namespace WireFrame {

// GPU vertex/index buffer. Content is uploaded once at creation time (CreateVertexBuffer);
// dynamic/streaming buffers are out of scope for the initial milestone.
class IBuffer {
public:
    virtual ~IBuffer() = default;

    virtual uint64_t GetSize() const = 0;
    virtual uint32_t GetStride() const = 0;
};

} // namespace WireFrame
