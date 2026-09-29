#pragma once

#include "WireFrame/Core/Application.h"
#include "WireFrame/Scene/Scene.h"
#include "WireFrame/Scene/Entity.h"
#include "WireFrame/RHI/IBuffer.h"
#include "WireFrame/RHI/ITexture.h"
#include "WireFrame/RHI/IPipelineState.h"
#include "WireFrame/RHI/ICommandList.h"
#include "WireFrame/Scripting/LuaScriptEngine.h"

#include "Panels/SceneHierarchyPanel.h"
#include "Panels/InspectorPanel.h"
#include "Panels/ContentBrowserPanel.h"
#include "Panels/ConsolePanel.h"
#include "Panels/ViewportPanel.h"
#include "EditorCamera.h"

#include <vector>

namespace WireFrame { class Entity; }

class EditorApp : public WireFrame::Application {
public:
    explicit EditorApp(WireFrame::GraphicsAPI api);

protected:
    void OnUpdate(float deltaTime) override;
    void OnRender() override;
    void OnImGuiRender() override;

private:
    void SetupDemoScene();
    void SetupRenderResources();

    WireFrame::Ref<WireFrame::Scene> m_ActiveScene;
    WireFrame::LuaScriptEngine m_ScriptEngine;

    WireFrame::Ref<WireFrame::ITexture> m_ViewportTarget;
    uint32_t m_ViewportWidth = 1280;
    uint32_t m_ViewportHeight = 720;

    WireFrame::Ref<WireFrame::IPipelineState> m_CubePipeline;
    // One uniform buffer per drawn entity this frame (grown on demand, never shrunk). Each entity
    // needs its own buffer: the GPU only reads them once the whole frame's command list is
    // submitted, so reusing a single buffer across draws would leave every earlier draw pointing
    // at the last entity's matrix by the time the GPU actually executes them.
    std::vector<WireFrame::Ref<WireFrame::IBuffer>> m_MVPBuffers;

    EditorCamera m_Camera;

    SceneHierarchyPanel m_SceneHierarchyPanel;
    InspectorPanel m_InspectorPanel;
    ContentBrowserPanel m_ContentBrowserPanel;
    ConsolePanel m_ConsolePanel;
    ViewportPanel m_ViewportPanel;
};
