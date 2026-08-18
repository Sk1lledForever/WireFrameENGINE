#pragma once

#include "WireFrame/Core/Base.h"
#include "WireFrame/Core/Window.h"
#include "WireFrame/RHI/RHITypes.h"
#include "WireFrame/RHI/IRenderDevice.h"

namespace WireFrame {

struct ApplicationSpec {
    std::string name = "WireFrame Application";
    uint32_t width = 1600;
    uint32_t height = 900;
    GraphicsAPI api = GraphicsAPI::D3D12;
};

// Owns the window + render device and drives the main loop. Editor/game executables derive
// from this and override OnUpdate/OnImGuiRender rather than writing their own WinMain loop.
class WF_API Application {
public:
    explicit Application(const ApplicationSpec& spec);
    virtual ~Application();

    void Run();

    Window& GetWindow() { return *m_Window; }
    IRenderDevice& GetRenderDevice() { return *m_RenderDevice; }

protected:
    // Called once per frame, before rendering, with the delta time in seconds.
    virtual void OnUpdate(float deltaTime) {}
    // Called once per frame after BeginFrame, before ImGui - issue 3D draw calls here
    // (typically into an offscreen render target via GetRenderDevice().BeginRenderPass/EndRenderPass).
    virtual void OnRender() {}
    // Called once per frame between NewImGuiFrame/RenderImGuiDrawData - build ImGui UI here.
    virtual void OnImGuiRender() {}

private:
    ApplicationSpec m_Spec;
    Scope<Window> m_Window;
    Ref<IRenderDevice> m_RenderDevice;
    bool m_Running = true;
};

} // namespace WireFrame
