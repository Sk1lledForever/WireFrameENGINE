#pragma once

#include "WireFrame/Core/Base.h"
#include "WireFrame/Scene/Scene.h"
#include "WireFrame/Scene/Entity.h"

// Docked panel listing every entity in the active scene. Selecting one drives InspectorPanel.
class SceneHierarchyPanel {
public:
    void SetContext(const WireFrame::Ref<WireFrame::Scene>& scene);
    void OnImGuiRender();

    WireFrame::Entity GetSelectedEntity() const { return m_SelectionContext; }

private:
    void DrawEntityNode(WireFrame::Entity entity);

    WireFrame::Ref<WireFrame::Scene> m_Context;
    WireFrame::Entity m_SelectionContext;
};
