#include "WireFrame/Core/Application.h"
#include "WireFrame/Core/Log.h"
#include "WireFrame/RHI/RHIFactory.h"

#include <imgui.h>
#include <chrono>

namespace WireFrame {

Application::Application(const ApplicationSpec& spec) : m_Spec(spec) {
    WindowProps props;
    props.title = spec.name;
    props.width = spec.width;
    props.height = spec.height;
    m_Window = Window::Create(props);

    m_RenderDevice = CreateRenderDevice(spec.api);
    m_RenderDevice->Init(m_Window->GetNativeHandle(), m_Window->GetWidth(), m_Window->GetHeight());
    m_RenderDevice->InitImGuiBackend(m_Window->GetNativeHandle());

    m_Window->SetResizeCallback([this](uint32_t width, uint32_t height) {
        m_RenderDevice->OnResize(width, height);
    });
    m_Window->SetCloseCallback([this]() { m_Running = false; });
}

Application::~Application() {
    m_RenderDevice->ShutdownImGuiBackend();
    m_RenderDevice->Shutdown();
}

void Application::Run() {
    auto lastTime = std::chrono::high_resolution_clock::now();

    while (m_Running && !m_Window->ShouldClose()) {
        auto now = std::chrono::high_resolution_clock::now();
        float deltaTime = std::chrono::duration<float>(now - lastTime).count();
        lastTime = now;

        m_Window->PumpMessages();
        if (!m_Running || m_Window->ShouldClose()) break;

        OnUpdate(deltaTime);

        m_RenderDevice->BeginFrame();

        OnRender();

        m_RenderDevice->NewImGuiFrame();
        ImGui::NewFrame();
        OnImGuiRender();
        ImGui::Render();
        m_RenderDevice->RenderImGuiDrawData();

        m_RenderDevice->EndFrame();
    }
}

} // namespace WireFrame
