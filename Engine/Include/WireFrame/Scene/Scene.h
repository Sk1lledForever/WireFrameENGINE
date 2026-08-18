#pragma once

#include "WireFrame/Core/Base.h"

#include <entt/entt.hpp>
#include <string>

namespace WireFrame {

class Entity;

// Owns the EnTT registry for one loaded scene/level. Entities are lightweight handles
// (see Entity.h); component storage lives here.
class WF_API Scene {
public:
    Scene() = default;

    Entity CreateEntity(const std::string& name = "Entity");
    void DestroyEntity(Entity entity);

    entt::registry& GetRegistry() { return m_Registry; }

    template<typename... Components>
    auto View() {
        return m_Registry.view<Components...>();
    }

private:
    entt::registry m_Registry;
    friend class Entity;
};

} // namespace WireFrame
