#pragma once

#include "WireFrame/Scene/Entity.h"

// Docked panel showing/editing the components of the currently selected entity.
class InspectorPanel {
public:
    void OnImGuiRender(WireFrame::Entity selected);
};
