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
    void SetupCubeResources();

    WireFrame::Ref<WireFrame::Scene> m_ActiveScene;
    WireFrame::LuaScriptEngine m_ScriptEngine;

    WireFrame::Ref<WireFrame::ITexture> m_ViewportTarget;
    uint32_t m_ViewportWidth = 1280;
    uint32_t m_ViewportHeight = 720;

    WireFrame::Ref<WireFrame::IPipelineState> m_CubePipeline;
    WireFrame::Ref<WireFrame::IBuffer> m_CubeVertexBuffer;
    WireFrame::Ref<WireFrame::IBuffer> m_CubeIndexBuffer;
    WireFrame::Ref<WireFrame::IBuffer> m_MVPUniformBuffer;

    EditorCamera m_Camera;

    SceneHierarchyPanel m_SceneHierarchyPanel;
    InspectorPanel m_InspectorPanel;
    ContentBrowserPanel m_ContentBrowserPanel;
    ConsolePanel m_ConsolePanel;
    ViewportPanel m_ViewportPanel;
};
