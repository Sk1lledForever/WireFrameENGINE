#include "WireFrame/Scene/Scene.h"
#include "WireFrame/Scene/Entity.h"
#include "WireFrame/Scene/Components.h"

namespace WireFrame {

Entity Scene::CreateEntity(const std::string& name) {
    Entity entity(m_Registry.create(), this);
    entity.AddComponent<NameComponent>(name);
    entity.AddComponent<TransformComponent>();
    return entity;
}

void Scene::DestroyEntity(Entity entity) {
    m_Registry.destroy(entity.GetHandle());
}

} // namespace WireFrame
