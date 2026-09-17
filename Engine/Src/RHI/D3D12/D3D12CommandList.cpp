#include "RHI/D3D12/D3D12RenderDevice.h"

namespace WireFrame {

void D3D12CommandList::SetViewport(const RHIViewport& viewport) {
    if (!cmdList) return;

    D3D12_VIEWPORT vp{};
    vp.TopLeftX = viewport.x;
    vp.TopLeftY = viewport.y;
    vp.Width = viewport.width;
    vp.Height = viewport.height;
    vp.MinDepth = viewport.minDepth;
    vp.MaxDepth = viewport.maxDepth;
    cmdList->RSSetViewports(1, &vp);
}

void D3D12CommandList::SetScissorRect(const RHIRect& rect) {
    if (!cmdList) return;

    D3D12_RECT scissor{};
    scissor.left = rect.x;
    scissor.top = rect.y;
    scissor.right = rect.x + static_cast<LONG>(rect.width);
    scissor.bottom = rect.y + static_cast<LONG>(rect.height);
    cmdList->RSSetScissorRects(1, &scissor);
}

void D3D12CommandList::SetPipeline(const Ref<IPipelineState>& pipeline) {
    if (!cmdList || !pipeline) return;

    auto* d3dPipeline = static_cast<D3D12PipelineState*>(pipeline.get());
    cmdList->SetGraphicsRootSignature(d3dPipeline->rootSignature.Get());
    cmdList->SetPipelineState(d3dPipeline->pso.Get());
    cmdList->IASetPrimitiveTopology(d3dPipeline->topology);
}

void D3D12CommandList::SetVertexBuffer(const Ref<IBuffer>& buffer) {
    if (!cmdList || !buffer) return;

    auto* d3dBuffer = static_cast<D3D12Buffer*>(buffer.get());
    cmdList->IASetVertexBuffers(0, 1, &d3dBuffer->vbView);
}

void D3D12CommandList::SetIndexBuffer(const Ref<IBuffer>& buffer) {
    if (!cmdList || !buffer) return;

    auto* d3dBuffer = static_cast<D3D12Buffer*>(buffer.get());
    cmdList->IASetIndexBuffer(&d3dBuffer->ibView);
}

void D3D12CommandList::SetUniformBuffer(const Ref<IBuffer>& buffer) {
    if (!cmdList || !buffer) return;

    auto* d3dBuffer = static_cast<D3D12Buffer*>(buffer.get());
    // Root CBV: no descriptor heap indirection needed, just the resource's GPU virtual address.
    cmdList->SetGraphicsRootConstantBufferView(0, d3dBuffer->resource->GetGPUVirtualAddress());
}

void D3D12CommandList::Draw(uint32_t vertexCount, uint32_t startVertex) {
    if (!cmdList) return;
    cmdList->DrawInstanced(vertexCount, 1, startVertex, 0);
}

void D3D12CommandList::DrawIndexed(uint32_t indexCount, uint32_t startIndex, int32_t baseVertex) {
    if (!cmdList) return;
    cmdList->DrawIndexedInstanced(indexCount, 1, startIndex, baseVertex, 0);
}

} // namespace WireFrame
