#include "Panels/InspectorPanel.h"
#include "WireFrame/Scene/Components.h"

#include <imgui.h>
#include <cstdio>
#include <cstring>

using namespace WireFrame;

static void DrawVec3Control(const char* label, glm::vec3& values, float speed = 0.1f) {
    ImGui::PushID(label);
    ImGui::Columns(2);
    ImGui::SetColumnWidth(0, 100.0f);
    ImGui::Text("%s", label);
    ImGui::NextColumn();
    float itemWidth = (ImGui::CalcItemWidth() - 2.0f * ImGui::GetStyle().ItemInnerSpacing.x) / 3.0f;
    ImGui::SetNextItemWidth(itemWidth);
    ImGui::DragFloat("##X", &values.x, speed);
    ImGui::SameLine();
    ImGui::SetNextItemWidth(itemWidth);
    ImGui::DragFloat("##Y", &values.y, speed);
    ImGui::SameLine();
    ImGui::SetNextItemWidth(itemWidth);
    ImGui::DragFloat("##Z", &values.z, speed);
    ImGui::Columns(1);
    ImGui::PopID();
}

void InspectorPanel::OnImGuiRender(Entity selected) {
    ImGui::Begin("Inspector");

    if (selected && selected.IsValid()) {
        if (selected.HasComponent<NameComponent>()) {
            auto& name = selected.GetComponent<NameComponent>().name;
            char buffer[256];
            std::snprintf(buffer, sizeof(buffer), "%s", name.c_str());
            if (ImGui::InputText("Name", buffer, sizeof(buffer))) {
                name = buffer;
            }
        }

        if (selected.HasComponent<TransformComponent>()) {
            if (ImGui::CollapsingHeader("Transform", ImGuiTreeNodeFlags_DefaultOpen)) {
                auto& transform = selected.GetComponent<TransformComponent>();
                DrawVec3Control("Position", transform.position);
                DrawVec3Control("Rotation", transform.rotationEuler);
                DrawVec3Control("Scale", transform.scale, 0.05f);
            }
        }
    } else {
        ImGui::TextDisabled("No entity selected");
    }

    ImGui::End();
}
