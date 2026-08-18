#include "Panels/SceneHierarchyPanel.h"
#include "WireFrame/Scene/Components.h"

#include <imgui.h>

using namespace WireFrame;

void SceneHierarchyPanel::SetContext(const Ref<Scene>& scene) {
    m_Context = scene;
    m_SelectionContext = {};
}

void SceneHierarchyPanel::OnImGuiRender() {
    ImGui::Begin("Hierarchy");

    if (m_Context) {
        auto view = m_Context->GetRegistry().view<NameComponent>();
        for (auto entityHandle : view) {
            Entity entity{ entityHandle, m_Context.get() };
            DrawEntityNode(entity);
        }

        if (ImGui::IsMouseDown(ImGuiMouseButton_Left) && ImGui::IsWindowHovered()) {
            m_SelectionContext = {};
        }
    }

    ImGui::End();
}

void SceneHierarchyPanel::DrawEntityNode(Entity entity) {
    auto& name = entity.GetComponent<NameComponent>().name;

    ImGuiTreeNodeFlags flags = (m_SelectionContext == entity ? ImGuiTreeNodeFlags_Selected : 0)
        | ImGuiTreeNodeFlags_OpenOnArrow | ImGuiTreeNodeFlags_Leaf | ImGuiTreeNodeFlags_SpanAvailWidth;

    bool opened = ImGui::TreeNodeEx(reinterpret_cast<void*>(static_cast<uint64_t>(entity.GetHandle())), flags, "%s", name.c_str());
    if (ImGui::IsItemClicked()) {
        m_SelectionContext = entity;
    }
    if (opened) {
        ImGui::TreePop();
    }
}
