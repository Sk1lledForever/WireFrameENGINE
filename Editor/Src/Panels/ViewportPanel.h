#pragma once

#include "WireFrame/Core/Base.h"
#include "WireFrame/RHI/IRenderDevice.h"
#include "WireFrame/RHI/ITexture.h"

// Docked panel that displays the engine's offscreen scene render target. Reports the panel's
// current content size back to EditorApp so the render target can be resized to match.
class ViewportPanel {
public:
    void OnImGuiRender(WireFrame::IRenderDevice& device, const WireFrame::Ref<WireFrame::ITexture>& target);

    uint32_t GetWidth() const { return m_Width; }
    uint32_t GetHeight() const { return m_Height; }
    bool IsFocused() const { return m_Focused; }

private:
    uint32_t m_Width = 1280;
    uint32_t m_Height = 720;
    bool m_Focused = false;
};
