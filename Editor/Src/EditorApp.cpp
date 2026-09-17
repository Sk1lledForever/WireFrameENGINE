#include "EditorApp.h"
#include "WireFrame/Core/Log.h"
#include "WireFrame/Scene/Components.h"

#include <imgui.h>
#include <Windows.h>
#include <filesystem>
#include <iterator>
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
    SetupCubeResources();

    WF_INFO("WireFrame Editor ready ({0})", api == GraphicsAPI::D3D12 ? "Direct3D 12" : "Vulkan");
}

void EditorApp::SetupDemoScene() {
    m_ActiveScene = MakeRef<Scene>();

    Entity cube = m_ActiveScene->CreateEntity("Cube");
    cube.GetComponent<TransformComponent>().position = { 0.0f, 0.0f, 0.0f };

    Entity camera = m_ActiveScene->CreateEntity("Camera");
    camera.GetComponent<TransformComponent>().position = { 0.0f, 0.0f, -3.0f };

    m_SceneHierarchyPanel.SetContext(m_ActiveScene);
}

void EditorApp::SetupCubeResources() {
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
    desc.depthFormat = RHIFormat::D32_FLOAT;
    m_CubePipeline = device.CreatePipeline(desc);

    // 8 corners of a unit cube, each given a distinct color so depth-correct occlusion is obvious
    // (a wrong depth test shows the wrong face's color through the "front" one).
    float vertices[] = {
        -0.5f, -0.5f, -0.5f,   1.0f, 0.0f, 0.0f, // 0
         0.5f, -0.5f, -0.5f,   0.0f, 1.0f, 0.0f, // 1
         0.5f,  0.5f, -0.5f,   0.0f, 0.0f, 1.0f, // 2
        -0.5f,  0.5f, -0.5f,   1.0f, 1.0f, 0.0f, // 3
        -0.5f, -0.5f,  0.5f,   1.0f, 0.0f, 1.0f, // 4
         0.5f, -0.5f,  0.5f,   0.0f, 1.0f, 1.0f, // 5
         0.5f,  0.5f,  0.5f,   1.0f, 1.0f, 1.0f, // 6
        -0.5f,  0.5f,  0.5f,   1.0f, 0.5f, 0.0f, // 7
    };
    uint32_t indices[] = {
        0, 1, 2,  0, 2, 3, // back
        4, 6, 5,  4, 7, 6, // front
        0, 3, 7,  0, 7, 4, // left
        1, 5, 6,  1, 6, 2, // right
        0, 4, 5,  0, 5, 1, // bottom
        3, 2, 6,  3, 6, 7, // top
    };
    m_CubeVertexBuffer = device.CreateVertexBuffer(vertices, sizeof(vertices), sizeof(float) * 6);
    m_CubeIndexBuffer = device.CreateIndexBuffer(indices, sizeof(indices), static_cast<uint32_t>(std::size(indices)));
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
    cmdList->SetPipeline(m_CubePipeline);
    cmdList->SetVertexBuffer(m_CubeVertexBuffer);
    cmdList->SetIndexBuffer(m_CubeIndexBuffer);
    cmdList->SetUniformBuffer(m_MVPUniformBuffer);
    cmdList->DrawIndexed(36);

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
