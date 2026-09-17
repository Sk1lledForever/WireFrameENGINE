#pragma once

#include "WireFrame/Core/Base.h"
#include "WireFrame/RHI/RHITypes.h"

namespace WireFrame {

class IBuffer;
class IPipelineState;

// Records draw commands for the current frame. Obtained each frame via
// IRenderDevice::GetCommandList() - one command list per frame, backend-managed lifetime.
class ICommandList {
public:
    virtual ~ICommandList() = default;

    virtual void SetViewport(const RHIViewport& viewport) = 0;
    virtual void SetScissorRect(const RHIRect& rect) = 0;
    virtual void SetPipeline(const Ref<IPipelineState>& pipeline) = 0;
    virtual void SetVertexBuffer(const Ref<IBuffer>& buffer) = 0;
    // Binds an index buffer created via IRenderDevice::CreateIndexBuffer (always uint32_t indices).
    virtual void SetIndexBuffer(const Ref<IBuffer>& buffer) = 0;
    // Binds a uniform buffer (see IRenderDevice::CreateUniformBuffer) at binding/register 0.
    // Must be called after SetPipeline (Vulkan needs the active pipeline's layout).
    virtual void SetUniformBuffer(const Ref<IBuffer>& buffer) = 0;
    virtual void Draw(uint32_t vertexCount, uint32_t startVertex = 0) = 0;
    virtual void DrawIndexed(uint32_t indexCount, uint32_t startIndex = 0, int32_t baseVertex = 0) = 0;
};

} // namespace WireFrame
