#include "EditorApp.h"
#include "WireFrame/Core/Log.h"
#include "WireFrame/Scene/Components.h"

#include <imgui.h>
#include <Windows.h>
#include <filesystem>
#include <glm/glm.hpp>

using namespace WireFrame;

namespace {
std::filesystem::path GetExecutableDirectory() {
    wchar_t buffer[MAX_PATH];
    GetModuleFileNameW(nullptr, buffer, MAX_PATH);
    return std::filesystem::path(buffer).parent_path();
}
}

EditorApp::EditorApp(GraphicsAPI api)
    : Application(ApplicationSpec{ "WireFrame Editor", 1600, 900, api }) {
    m_ScriptEngine.Init();

    SetupDemoScene();
    SetupTriangleResources();

    WF_INFO("WireFrame Editor ready ({0})", api == GraphicsAPI::D3D12 ? "Direct3D 12" : "Vulkan");
}

void EditorApp::SetupDemoScene() {
    m_ActiveScene = MakeRef<Scene>();

    Entity triangle = m_ActiveScene->CreateEntity("Triangle");
    triangle.GetComponent<TransformComponent>().position = { 0.0f, 0.0f, 0.0f };

    Entity camera = m_ActiveScene->CreateEntity("Camera");
    camera.GetComponent<TransformComponent>().position = { 0.0f, 0.0f, -3.0f };

    m_SceneHierarchyPanel.SetContext(m_ActiveScene);
}

void EditorApp::SetupTriangleResources() {
    auto& device = GetRenderDevice();
    auto exeDir = GetExecutableDirectory();

    m_ViewportTarget = device.CreateRenderTarget(m_ViewportWidth, m_ViewportHeight);

    PipelineDesc desc;
    if (device.GetAPI() == GraphicsAPI::D3D12) {
        desc.vertexShaderPath = (exeDir / "Assets" / "Shaders" / "HLSL" / "Triangle.hlsl").string();
        desc.pixelShaderPath = desc.vertexShaderPath;
    } else {
        desc.vertexShaderPath = (exeDir / "Assets" / "Shaders" / "GLSL" / "Triangle.vert.spv").string();
        desc.pixelShaderPath = (exeDir / "Assets" / "Shaders" / "GLSL" / "Triangle.frag.spv").string();
    }
    desc.inputLayout = {
        { "POSITION", 0, RHIFormat::R32G32B32_FLOAT, 0 },
        { "COLOR", 0, RHIFormat::R32G32B32_FLOAT, sizeof(float) * 3 },
    };
    desc.vertexStride = sizeof(float) * 6;
    desc.topology = PrimitiveTopology::TriangleList;
    desc.colorFormat = RHIFormat::RGBA8_UNORM;
    m_TrianglePipeline = device.CreatePipeline(desc);

    float vertices[] = {
         0.0f,  0.5f, 0.0f,   1.0f, 0.0f, 0.0f,
         0.5f, -0.5f, 0.0f,   0.0f, 1.0f, 0.0f,
        -0.5f, -0.5f, 0.0f,   0.0f, 0.0f, 1.0f,
    };
    m_TriangleVertexBuffer = device.CreateVertexBuffer(vertices, sizeof(vertices), sizeof(float) * 6);
    m_MVPUniformBuffer = device.CreateUniformBuffer(sizeof(glm::mat4));
}

void EditorApp::OnUpdate(float deltaTime) {
    m_Camera.OnUpdate(deltaTime, m_ViewportPanel.IsFocused());
}

void EditorApp::OnRender() {
    auto& device = GetRenderDevice();

    uint32_t panelWidth = m_ViewportPanel.GetWidth();
    uint32_t panelHeight = m_ViewportPanel.GetHeight();
    if (panelWidth > 0 && panelHeight > 0 && (panelWidth != m_ViewportWidth || panelHeight != m_ViewportHeight)) {
        m_ViewportWidth = panelWidth;
        m_ViewportHeight = panelHeight;
        device.ResizeRenderTarget(m_ViewportTarget, m_ViewportWidth, m_ViewportHeight);
    }
    m_Camera.SetViewportSize(static_cast<float>(m_ViewportWidth), static_cast<float>(m_ViewportHeight));

    // Vulkan's clip space has +Y pointing down relative to the D3D/GL convention GLM assumes.
    bool flipY = (device.GetAPI() == GraphicsAPI::Vulkan);
    glm::mat4 mvp = m_Camera.GetViewProjection(flipY); // model matrix is identity for now
    device.UpdateUniformBuffer(m_MVPUniformBuffer, &mvp, sizeof(mvp));

    RHIClearColor clearColor{ 0.12f, 0.12f, 0.15f, 1.0f };
    device.BeginRenderPass(m_ViewportTarget, clearColor);

    ICommandList* cmdList = device.GetCommandList();
    cmdList->SetPipeline(m_TrianglePipeline);
    cmdList->SetVertexBuffer(m_TriangleVertexBuffer);
    cmdList->SetUniformBuffer(m_MVPUniformBuffer);
    cmdList->Draw(3);

    device.EndRenderPass(m_ViewportTarget);
}

void EditorApp::OnImGuiRender() {
    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(viewport->WorkPos);
    ImGui::SetNextWindowSize(viewport->WorkSize);
    ImGui::SetNextWindowViewport(viewport->ID);

    ImGuiWindowFlags hostFlags = ImGuiWindowFlags_MenuBar | ImGuiWindowFlags_NoDocking
        | ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize
        | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoNavFocus;

    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
    ImGui::Begin("DockSpaceHost", nullptr, hostFlags);
    ImGui::PopStyleVar(3);

    ImGuiID dockspaceId = ImGui::GetID("WireFrameDockSpace");
    ImGui::DockSpace(dockspaceId, ImVec2(0.0f, 0.0f), ImGuiDockNodeFlags_None);

    if (ImGui::BeginMenuBar()) {
        if (ImGui::BeginMenu("File")) {
            ImGui::MenuItem("New Scene");
            ImGui::MenuItem("Open Scene");
            ImGui::MenuItem("Save Scene");
            ImGui::EndMenu();
        }
        ImGui::EndMenuBar();
    }
    ImGui::End();

    m_SceneHierarchyPanel.OnImGuiRender();
    m_InspectorPanel.OnImGuiRender(m_SceneHierarchyPanel.GetSelectedEntity());
    m_ContentBrowserPanel.OnImGuiRender();
    m_ConsolePanel.OnImGuiRender();
    m_ViewportPanel.OnImGuiRender(GetRenderDevice(), m_ViewportTarget);

    ImGui::Begin("Renderer");
    ImGui::Text("Graphics API: %s", GetRenderDevice().GetAPI() == GraphicsAPI::D3D12 ? "Direct3D 12" : "Vulkan");
    ImGui::Text("FPS: %.1f (%.3f ms)", ImGui::GetIO().Framerate, 1000.0f / ImGui::GetIO().Framerate);
    ImGui::Text("Viewport: %ux%u", m_ViewportWidth, m_ViewportHeight);
    ImGui::TextDisabled("Right-drag viewport to orbit, scroll to zoom");
    ImGui::End();
}
