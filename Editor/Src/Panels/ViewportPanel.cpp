#include "Panels/ViewportPanel.h"

#include <imgui.h>
#include <algorithm>

using namespace WireFrame;

void ViewportPanel::OnImGuiRender(IRenderDevice& device, const Ref<ITexture>& target) {
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
    ImGui::Begin("Viewport");

    m_Focused = ImGui::IsWindowFocused();

    ImVec2 avail = ImGui::GetContentRegionAvail();
    m_Width = static_cast<uint32_t>(std::max(avail.x, 1.0f));
    m_Height = static_cast<uint32_t>(std::max(avail.y, 1.0f));

    if (target) {
        ImTextureID texId = (ImTextureID)device.GetImGuiTextureID(target);
        ImGui::Image(texId, ImVec2(static_cast<float>(target->GetWidth()), static_cast<float>(target->GetHeight())));
    }

    ImGui::End();
    ImGui::PopStyleVar();
}
