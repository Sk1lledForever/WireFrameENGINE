#include "RHI/D3D12/D3D12RenderDevice.h"

#include <d3dcompiler.h>

namespace WireFrame {

namespace {

std::wstring ToWide(const std::string& s) {
    if (s.empty()) return std::wstring();
    int size = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), nullptr, 0);
    std::wstring result(size, 0);
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), result.data(), size);
    return result;
}

DXGI_FORMAT ToDxgiFormat(RHIFormat format) {
    switch (format) {
        case RHIFormat::RGBA8_UNORM:        return DXGI_FORMAT_R8G8B8A8_UNORM;
        case RHIFormat::BGRA8_UNORM:        return DXGI_FORMAT_B8G8R8A8_UNORM;
        case RHIFormat::R32G32_FLOAT:       return DXGI_FORMAT_R32G32_FLOAT;
        case RHIFormat::R32G32B32_FLOAT:    return DXGI_FORMAT_R32G32B32_FLOAT;
        case RHIFormat::R32G32B32A32_FLOAT: return DXGI_FORMAT_R32G32B32A32_FLOAT;
        case RHIFormat::D32_FLOAT:          return DXGI_FORMAT_D32_FLOAT;
        default:                            return DXGI_FORMAT_UNKNOWN;
    }
}

D3D12_RESOURCE_BARRIER MakeTransitionBarrier(ID3D12Resource* resource, D3D12_RESOURCE_STATES before, D3D12_RESOURCE_STATES after) {
    D3D12_RESOURCE_BARRIER barrier{};
    barrier.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
    barrier.Flags = D3D12_RESOURCE_BARRIER_FLAG_NONE;
    barrier.Transition.pResource = resource;
    barrier.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
    barrier.Transition.StateBefore = before;
    barrier.Transition.StateAfter = after;
    return barrier;
}

} // namespace

// ---------------------------------------------------------------------------
// Shader compilation
// ---------------------------------------------------------------------------
Ref<IShader> D3D12RenderDevice::CreateShaderFromFile(const ShaderDesc& desc) {
    const char* target = (desc.stage == ShaderStage::Vertex) ? "vs_5_1" : "ps_5_1";

    UINT compileFlags = 0;
#if defined(WF_DEBUG)
    compileFlags |= D3DCOMPILE_DEBUG | D3DCOMPILE_SKIP_OPTIMIZATION;
#endif

    std::wstring widePath = ToWide(desc.sourcePath);

    ComPtr<ID3DBlob> shaderBlob;
    ComPtr<ID3DBlob> errorBlob;
    HRESULT hr = D3DCompileFromFile(
        widePath.c_str(), nullptr, D3D_COMPILE_STANDARD_FILE_INCLUDE,
        desc.entryPoint.c_str(), target, compileFlags, 0, &shaderBlob, &errorBlob);

    if (FAILED(hr)) {
        if (errorBlob) {
            WF_CORE_ERROR("Shader compile failed ({0}, entry={1}): {2}", desc.sourcePath, desc.entryPoint,
                          static_cast<const char*>(errorBlob->GetBufferPointer()));
        } else {
            WF_CORE_ERROR("Shader compile failed ({0}, entry={1}): HRESULT 0x{2:x}", desc.sourcePath, desc.entryPoint, static_cast<unsigned>(hr));
        }
        throw std::runtime_error("Shader compilation failed: " + desc.sourcePath);
    }

    auto shader = MakeRef<D3D12Shader>();
    shader->blob = shaderBlob;
    shader->stage = desc.stage;
    return shader;
}

// ---------------------------------------------------------------------------
// Vertex buffer
// ---------------------------------------------------------------------------
Ref<IBuffer> D3D12RenderDevice::CreateVertexBuffer(const void* data, uint64_t size, uint32_t stride) {
    D3D12_HEAP_PROPERTIES heapProps{};
    heapProps.Type = D3D12_HEAP_TYPE_UPLOAD;

    D3D12_RESOURCE_DESC resourceDesc{};
    resourceDesc.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
    resourceDesc.Width = size;
    resourceDesc.Height = 1;
    resourceDesc.DepthOrArraySize = 1;
    resourceDesc.MipLevels = 1;
    resourceDesc.Format = DXGI_FORMAT_UNKNOWN;
    resourceDesc.SampleDesc.Count = 1;
    resourceDesc.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
    resourceDesc.Flags = D3D12_RESOURCE_FLAG_NONE;

    auto buffer = MakeRef<D3D12Buffer>();
    WF_D3D12_CHECK(m_Device->CreateCommittedResource(
        &heapProps, D3D12_HEAP_FLAG_NONE, &resourceDesc,
        D3D12_RESOURCE_STATE_GENERIC_READ, nullptr, IID_PPV_ARGS(&buffer->resource)));

    if (data && size > 0) {
        void* mapped = nullptr;
        D3D12_RANGE readRange{ 0, 0 }; // we don't intend to read from this resource on the CPU
        WF_D3D12_CHECK(buffer->resource->Map(0, &readRange, &mapped));
        memcpy(mapped, data, static_cast<size_t>(size));
        buffer->resource->Unmap(0, nullptr);
    }

    buffer->vbView.BufferLocation = buffer->resource->GetGPUVirtualAddress();
    buffer->vbView.SizeInBytes = static_cast<UINT>(size);
    buffer->vbView.StrideInBytes = stride;
    buffer->size = size;
    buffer->stride = stride;

    return buffer;
}

// ---------------------------------------------------------------------------
// Index buffer
// ---------------------------------------------------------------------------
Ref<IBuffer> D3D12RenderDevice::CreateIndexBuffer(const void* data, uint64_t size, uint32_t indexCount) {
    D3D12_HEAP_PROPERTIES heapProps{};
    heapProps.Type = D3D12_HEAP_TYPE_UPLOAD;

    D3D12_RESOURCE_DESC resourceDesc{};
    resourceDesc.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
    resourceDesc.Width = size;
    resourceDesc.Height = 1;
    resourceDesc.DepthOrArraySize = 1;
    resourceDesc.MipLevels = 1;
    resourceDesc.Format = DXGI_FORMAT_UNKNOWN;
    resourceDesc.SampleDesc.Count = 1;
    resourceDesc.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
    resourceDesc.Flags = D3D12_RESOURCE_FLAG_NONE;

    auto buffer = MakeRef<D3D12Buffer>();
    WF_D3D12_CHECK(m_Device->CreateCommittedResource(
        &heapProps, D3D12_HEAP_FLAG_NONE, &resourceDesc,
        D3D12_RESOURCE_STATE_GENERIC_READ, nullptr, IID_PPV_ARGS(&buffer->resource)));

    if (data && size > 0) {
        void* mapped = nullptr;
        D3D12_RANGE readRange{ 0, 0 };
        WF_D3D12_CHECK(buffer->resource->Map(0, &readRange, &mapped));
        memcpy(mapped, data, static_cast<size_t>(size));
        buffer->resource->Unmap(0, nullptr);
    }

    buffer->ibView.BufferLocation = buffer->resource->GetGPUVirtualAddress();
    buffer->ibView.SizeInBytes = static_cast<UINT>(size);
    buffer->ibView.Format = DXGI_FORMAT_R32_UINT;
    buffer->indexCount = indexCount;
    buffer->size = size;
    buffer->stride = sizeof(uint32_t);

    return buffer;
}

// ---------------------------------------------------------------------------
// Uniform buffer
// ---------------------------------------------------------------------------
Ref<IBuffer> D3D12RenderDevice::CreateUniformBuffer(uint64_t size) {
    // D3D12 constant buffers must be 256-byte aligned in size.
    const uint64_t alignedSize = (size + 255) & ~static_cast<uint64_t>(255);

    D3D12_HEAP_PROPERTIES heapProps{};
    heapProps.Type = D3D12_HEAP_TYPE_UPLOAD;

    D3D12_RESOURCE_DESC resourceDesc{};
    resourceDesc.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
    resourceDesc.Width = alignedSize;
    resourceDesc.Height = 1;
    resourceDesc.DepthOrArraySize = 1;
    resourceDesc.MipLevels = 1;
    resourceDesc.Format = DXGI_FORMAT_UNKNOWN;
    resourceDesc.SampleDesc.Count = 1;
    resourceDesc.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
    resourceDesc.Flags = D3D12_RESOURCE_FLAG_NONE;

    auto buffer = MakeRef<D3D12Buffer>();
    WF_D3D12_CHECK(m_Device->CreateCommittedResource(
        &heapProps, D3D12_HEAP_FLAG_NONE, &resourceDesc,
        D3D12_RESOURCE_STATE_GENERIC_READ, nullptr, IID_PPV_ARGS(&buffer->resource)));

    // Kept persistently mapped for the buffer's lifetime - upload-heap CBVs are meant to be
    // written every frame via plain memcpy, no map/unmap churn needed.
    D3D12_RANGE readRange{ 0, 0 };
    WF_D3D12_CHECK(buffer->resource->Map(0, &readRange, &buffer->mappedPtr));

    buffer->size = size;
    buffer->stride = 0;
    return buffer;
}

void D3D12RenderDevice::UpdateUniformBuffer(const Ref<IBuffer>& buffer, const void* data, uint64_t size) {
    if (!buffer || !data) return;
    auto* d3dBuffer = static_cast<D3D12Buffer*>(buffer.get());
    if (!d3dBuffer->mappedPtr) return;
    memcpy(d3dBuffer->mappedPtr, data, static_cast<size_t>(size));
}

// ---------------------------------------------------------------------------
// Pipeline
// ---------------------------------------------------------------------------
Ref<IPipelineState> D3D12RenderDevice::CreatePipeline(const PipelineDesc& desc) {
    ShaderDesc vsDesc;
    vsDesc.stage = ShaderStage::Vertex;
    vsDesc.sourcePath = desc.vertexShaderPath;
    vsDesc.entryPoint = "VSMain";
    Ref<IShader> vs = CreateShaderFromFile(vsDesc);

    ShaderDesc psDesc;
    psDesc.stage = ShaderStage::Pixel;
    psDesc.sourcePath = desc.pixelShaderPath;
    psDesc.entryPoint = "PSMain";
    Ref<IShader> ps = CreateShaderFromFile(psDesc);

    auto* d3dVs = static_cast<D3D12Shader*>(vs.get());
    auto* d3dPs = static_cast<D3D12Shader*>(ps.get());

    auto pipeline = MakeRef<D3D12PipelineState>();

    // Root signature: one root CBV (register b0) for the per-draw MVP uniform buffer - see
    // IRenderDevice::CreateUniformBuffer/ICommandList::SetUniformBuffer. A root CBV needs no
    // descriptor heap/table indirection, just the buffer's GPU virtual address at draw time.
    D3D12_ROOT_PARAMETER rootParam{};
    rootParam.ParameterType = D3D12_ROOT_PARAMETER_TYPE_CBV;
    rootParam.Descriptor.ShaderRegister = 0;
    rootParam.Descriptor.RegisterSpace = 0;
    rootParam.ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;

    D3D12_ROOT_SIGNATURE_DESC rootSigDesc{};
    rootSigDesc.NumParameters = 1;
    rootSigDesc.pParameters = &rootParam;
    rootSigDesc.NumStaticSamplers = 0;
    rootSigDesc.pStaticSamplers = nullptr;
    rootSigDesc.Flags = D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT;

    ComPtr<ID3DBlob> signatureBlob;
    ComPtr<ID3DBlob> signatureErrorBlob;
    HRESULT hr = D3D12SerializeRootSignature(&rootSigDesc, D3D_ROOT_SIGNATURE_VERSION_1,
        &signatureBlob, &signatureErrorBlob);
    if (FAILED(hr)) {
        if (signatureErrorBlob) {
            WF_CORE_ERROR("Root signature serialization failed: {0}", static_cast<const char*>(signatureErrorBlob->GetBufferPointer()));
        }
        WF_D3D12_CHECK(hr);
    }

    WF_D3D12_CHECK(m_Device->CreateRootSignature(0, signatureBlob->GetBufferPointer(), signatureBlob->GetBufferSize(),
        IID_PPV_ARGS(&pipeline->rootSignature)));

    // Input layout ---------------------------------------------------------------
    // The semantic name strings must stay alive until CreateGraphicsPipelineState is called.
    std::vector<D3D12_INPUT_ELEMENT_DESC> inputElements;
    inputElements.reserve(desc.inputLayout.size());
    for (const auto& element : desc.inputLayout) {
        D3D12_INPUT_ELEMENT_DESC elementDesc{};
        elementDesc.SemanticName = element.semanticName.c_str();
        elementDesc.SemanticIndex = element.semanticIndex;
        elementDesc.Format = ToDxgiFormat(element.format);
        elementDesc.InputSlot = 0;
        elementDesc.AlignedByteOffset = element.offset;
        elementDesc.InputSlotClass = D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA;
        elementDesc.InstanceDataStepRate = 0;
        inputElements.push_back(elementDesc);
    }

    D3D12_GRAPHICS_PIPELINE_STATE_DESC psoDesc{};
    psoDesc.pRootSignature = pipeline->rootSignature.Get();
    psoDesc.VS = { d3dVs->blob->GetBufferPointer(), d3dVs->blob->GetBufferSize() };
    psoDesc.PS = { d3dPs->blob->GetBufferPointer(), d3dPs->blob->GetBufferSize() };
    psoDesc.InputLayout = { inputElements.data(), static_cast<UINT>(inputElements.size()) };

    // Rasterizer state: cull mode none to avoid winding-order surprises for now.
    D3D12_RASTERIZER_DESC rasterDesc{};
    rasterDesc.FillMode = D3D12_FILL_MODE_SOLID;
    rasterDesc.CullMode = D3D12_CULL_MODE_NONE;
    rasterDesc.FrontCounterClockwise = FALSE;
    rasterDesc.DepthClipEnable = TRUE;
    psoDesc.RasterizerState = rasterDesc;

    // Blend state: opaque default (no blending).
    D3D12_BLEND_DESC blendDesc{};
    blendDesc.AlphaToCoverageEnable = FALSE;
    blendDesc.IndependentBlendEnable = FALSE;
    D3D12_RENDER_TARGET_BLEND_DESC rtBlend{};
    rtBlend.BlendEnable = FALSE;
    rtBlend.LogicOpEnable = FALSE;
    rtBlend.SrcBlend = D3D12_BLEND_ONE;
    rtBlend.DestBlend = D3D12_BLEND_ZERO;
    rtBlend.BlendOp = D3D12_BLEND_OP_ADD;
    rtBlend.SrcBlendAlpha = D3D12_BLEND_ONE;
    rtBlend.DestBlendAlpha = D3D12_BLEND_ZERO;
    rtBlend.BlendOpAlpha = D3D12_BLEND_OP_ADD;
    rtBlend.LogicOp = D3D12_LOGIC_OP_NOOP;
    rtBlend.RenderTargetWriteMask = D3D12_COLOR_WRITE_ENABLE_ALL;
    for (auto& rt : blendDesc.RenderTarget) rt = rtBlend;
    psoDesc.BlendState = blendDesc;

    // RHIFormat::Unknown (default) means this pipeline draws with depth testing disabled.
    const bool depthEnabled = desc.depthFormat != RHIFormat::Unknown;
    D3D12_DEPTH_STENCIL_DESC depthStencilDesc{};
    depthStencilDesc.DepthEnable = depthEnabled ? TRUE : FALSE;
    depthStencilDesc.DepthWriteMask = D3D12_DEPTH_WRITE_MASK_ALL;
    depthStencilDesc.DepthFunc = D3D12_COMPARISON_FUNC_LESS;
    depthStencilDesc.StencilEnable = FALSE;
    psoDesc.DepthStencilState = depthStencilDesc;
    psoDesc.DSVFormat = depthEnabled ? ToDxgiFormat(desc.depthFormat) : DXGI_FORMAT_UNKNOWN;

    psoDesc.SampleMask = UINT_MAX;
    psoDesc.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
    psoDesc.NumRenderTargets = 1;
    psoDesc.RTVFormats[0] = ToDxgiFormat(desc.colorFormat);
    psoDesc.SampleDesc.Count = 1;

    WF_D3D12_CHECK(m_Device->CreateGraphicsPipelineState(&psoDesc, IID_PPV_ARGS(&pipeline->pso)));

    switch (desc.topology) {
        case PrimitiveTopology::TriangleList:
        default:
            pipeline->topology = D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST;
            break;
    }

    return pipeline;
}

// ---------------------------------------------------------------------------
// Offscreen render targets
// ---------------------------------------------------------------------------
Ref<ITexture> D3D12RenderDevice::CreateRenderTarget(uint32_t width, uint32_t height) {
    auto texture = MakeRef<D3D12Texture>();
    texture->width = width;
    texture->height = height;
    texture->format = RHIFormat::RGBA8_UNORM;

    D3D12_HEAP_PROPERTIES heapProps{};
    heapProps.Type = D3D12_HEAP_TYPE_DEFAULT;

    D3D12_RESOURCE_DESC resourceDesc{};
    resourceDesc.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
    resourceDesc.Width = width;
    resourceDesc.Height = height;
    resourceDesc.DepthOrArraySize = 1;
    resourceDesc.MipLevels = 1;
    resourceDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    resourceDesc.SampleDesc.Count = 1;
    resourceDesc.Layout = D3D12_TEXTURE_LAYOUT_UNKNOWN;
    resourceDesc.Flags = D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET;

    D3D12_CLEAR_VALUE clearValue{};
    clearValue.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    clearValue.Color[0] = 0.0f;
    clearValue.Color[1] = 0.0f;
    clearValue.Color[2] = 0.0f;
    clearValue.Color[3] = 1.0f;

    WF_D3D12_CHECK(m_Device->CreateCommittedResource(
        &heapProps, D3D12_HEAP_FLAG_NONE, &resourceDesc,
        D3D12_RESOURCE_STATE_RENDER_TARGET, &clearValue, IID_PPV_ARGS(&texture->resource)));
    texture->currentState = D3D12_RESOURCE_STATE_RENDER_TARGET;

    // RTV: next free slot in the RTV heap, after the kFrameCount backbuffer RTVs.
    static UINT s_NextRtvIndex = kFrameCount;
    D3D12_CPU_DESCRIPTOR_HANDLE rtvHandle = m_RtvHeap->GetCPUDescriptorHandleForHeapStart();
    rtvHandle.ptr += static_cast<SIZE_T>(s_NextRtvIndex) * m_RtvDescriptorSize;
    s_NextRtvIndex++;

    D3D12_RENDER_TARGET_VIEW_DESC rtvDesc{};
    rtvDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    rtvDesc.ViewDimension = D3D12_RTV_DIMENSION_TEXTURE2D;
    m_Device->CreateRenderTargetView(texture->resource.Get(), &rtvDesc, rtvHandle);
    texture->rtvHandle = rtvHandle;

    // SRV: allocated from the shader-visible heap so ImGui can sample it in the Viewport panel.
    D3D12_GPU_DESCRIPTOR_HANDLE srvGpuHandle{};
    D3D12_CPU_DESCRIPTOR_HANDLE srvCpuHandle = AllocateSrvDescriptor(srvGpuHandle);

    D3D12_SHADER_RESOURCE_VIEW_DESC srvDesc{};
    srvDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    srvDesc.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
    srvDesc.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
    srvDesc.Texture2D.MipLevels = 1;
    m_Device->CreateShaderResourceView(texture->resource.Get(), &srvDesc, srvCpuHandle);

    texture->srvCpuHandle = srvCpuHandle;
    texture->srvGpuHandle = srvGpuHandle;

    CreateDepthBufferForTexture(*texture, width, height);

    return texture;
}

void D3D12RenderDevice::ResizeRenderTarget(const Ref<ITexture>& target, uint32_t width, uint32_t height) {
    if (!target || width == 0 || height == 0) return;

    auto* d3dTexture = static_cast<D3D12Texture*>(target.get());
    if (d3dTexture->width == width && d3dTexture->height == height) return;

    WaitForGpu();

    D3D12_HEAP_PROPERTIES heapProps{};
    heapProps.Type = D3D12_HEAP_TYPE_DEFAULT;

    D3D12_RESOURCE_DESC resourceDesc{};
    resourceDesc.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
    resourceDesc.Width = width;
    resourceDesc.Height = height;
    resourceDesc.DepthOrArraySize = 1;
    resourceDesc.MipLevels = 1;
    resourceDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    resourceDesc.SampleDesc.Count = 1;
    resourceDesc.Layout = D3D12_TEXTURE_LAYOUT_UNKNOWN;
    resourceDesc.Flags = D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET;

    D3D12_CLEAR_VALUE clearValue{};
    clearValue.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    clearValue.Color[0] = 0.0f;
    clearValue.Color[1] = 0.0f;
    clearValue.Color[2] = 0.0f;
    clearValue.Color[3] = 1.0f;

    d3dTexture->resource.Reset();
    WF_D3D12_CHECK(m_Device->CreateCommittedResource(
        &heapProps, D3D12_HEAP_FLAG_NONE, &resourceDesc,
        D3D12_RESOURCE_STATE_RENDER_TARGET, &clearValue, IID_PPV_ARGS(&d3dTexture->resource)));
    d3dTexture->currentState = D3D12_RESOURCE_STATE_RENDER_TARGET;
    d3dTexture->width = width;
    d3dTexture->height = height;

    // Recreate the views at the same (already-allocated) descriptor slots.
    D3D12_RENDER_TARGET_VIEW_DESC rtvDesc{};
    rtvDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    rtvDesc.ViewDimension = D3D12_RTV_DIMENSION_TEXTURE2D;
    m_Device->CreateRenderTargetView(d3dTexture->resource.Get(), &rtvDesc, d3dTexture->rtvHandle);

    D3D12_SHADER_RESOURCE_VIEW_DESC srvDesc{};
    srvDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    srvDesc.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
    srvDesc.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
    srvDesc.Texture2D.MipLevels = 1;
    m_Device->CreateShaderResourceView(d3dTexture->resource.Get(), &srvDesc, d3dTexture->srvCpuHandle);

    CreateDepthBufferForTexture(*d3dTexture, width, height);
}

// ---------------------------------------------------------------------------
// Render passes
// ---------------------------------------------------------------------------
void D3D12RenderDevice::BeginRenderPass(const Ref<ITexture>& target, const RHIClearColor& clearColor) {
    if (!target) return;
    auto* d3dTexture = static_cast<D3D12Texture*>(target.get());

    if (d3dTexture->currentState != D3D12_RESOURCE_STATE_RENDER_TARGET) {
        D3D12_RESOURCE_BARRIER barrier = MakeTransitionBarrier(
            d3dTexture->resource.Get(), d3dTexture->currentState, D3D12_RESOURCE_STATE_RENDER_TARGET);
        m_GraphicsCommandList->ResourceBarrier(1, &barrier);
        d3dTexture->currentState = D3D12_RESOURCE_STATE_RENDER_TARGET;
    }

    m_GraphicsCommandList->OMSetRenderTargets(1, &d3dTexture->rtvHandle, FALSE, &d3dTexture->dsvHandle);

    const float clear[4] = { clearColor.r, clearColor.g, clearColor.b, clearColor.a };
    m_GraphicsCommandList->ClearRenderTargetView(d3dTexture->rtvHandle, clear, 0, nullptr);
    m_GraphicsCommandList->ClearDepthStencilView(d3dTexture->dsvHandle, D3D12_CLEAR_FLAG_DEPTH, 1.0f, 0, 0, nullptr);

    D3D12_VIEWPORT viewport{ 0.0f, 0.0f, static_cast<float>(d3dTexture->width), static_cast<float>(d3dTexture->height), 0.0f, 1.0f };
    D3D12_RECT scissor{ 0, 0, static_cast<LONG>(d3dTexture->width), static_cast<LONG>(d3dTexture->height) };
    m_GraphicsCommandList->RSSetViewports(1, &viewport);
    m_GraphicsCommandList->RSSetScissorRects(1, &scissor);
}

void D3D12RenderDevice::EndRenderPass(const Ref<ITexture>& target) {
    if (!target) return;
    auto* d3dTexture = static_cast<D3D12Texture*>(target.get());

    if (d3dTexture->currentState != D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE) {
        D3D12_RESOURCE_BARRIER barrier = MakeTransitionBarrier(
            d3dTexture->resource.Get(), d3dTexture->currentState, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
        m_GraphicsCommandList->ResourceBarrier(1, &barrier);
        d3dTexture->currentState = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
    }
}

} // namespace WireFrame
