#pragma once

#include "WireFrame/Core/Log.h"

#include <Windows.h>
#include <wrl/client.h>
#include <d3d12.h>
#include <dxgi1_6.h>
#include <stdexcept>

namespace WireFrame {

using Microsoft::WRL::ComPtr;

inline void D3D12ThrowIfFailed(HRESULT hr, const char* what) {
    if (FAILED(hr)) {
        WF_CORE_CRITICAL("D3D12 call failed ({0:x}): {1}", static_cast<unsigned>(hr), what);
        throw std::runtime_error(what);
    }
}

#define WF_D3D12_CHECK(expr) ::WireFrame::D3D12ThrowIfFailed((expr), #expr)

static constexpr uint32_t kFrameCount = 2;

} // namespace WireFrame
