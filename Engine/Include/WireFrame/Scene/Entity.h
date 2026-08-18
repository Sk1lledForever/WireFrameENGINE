#pragma once

#include "WireFrame/Core/Assert.h"
#include "WireFrame/Scene/Scene.h"

#include <entt/entt.hpp>

namespace WireFrame {

// Lightweight handle into a Scene's EnTT registry. Copyable, compares equal by underlying
// entity id + owning scene - the actual component data lives in Scene::m_Registry.
class WF_API Entity {
public:
    Entity() = default;
    Entity(entt::entity handle, Scene* scene) : m_Handle(handle), m_Scene(scene) {}

    template<typename T, typename... Args>
    T& AddComponent(Args&&... args) {
        WF_ASSERT(!HasComponent<T>(), "Entity already has this component");
        return m_Scene->GetRegistry().emplace<T>(m_Handle, std::forward<Args>(args)...);
    }

    template<typename T>
    T& GetComponent() {
        WF_ASSERT(HasComponent<T>(), "Entity does not have this component");
        return m_Scene->GetRegistry().get<T>(m_Handle);
    }

    template<typename T>
    bool HasComponent() const {
        return m_Scene->GetRegistry().all_of<T>(m_Handle);
    }

    template<typename T>
    void RemoveComponent() {
        WF_ASSERT(HasComponent<T>(), "Entity does not have this component");
        m_Scene->GetRegistry().remove<T>(m_Handle);
    }

    entt::entity GetHandle() const { return m_Handle; }
    bool IsValid() const { return m_Scene && m_Scene->GetRegistry().valid(m_Handle); }

    operator bool() const { return IsValid(); }
    bool operator==(const Entity& other) const { return m_Handle == other.m_Handle && m_Scene == other.m_Scene; }
    bool operator!=(const Entity& other) const { return !(*this == other); }

private:
    entt::entity m_Handle{ entt::null };
    Scene* m_Scene = nullptr;
};

} // namespace WireFrame
