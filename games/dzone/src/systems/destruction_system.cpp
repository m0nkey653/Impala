#include "destruction_system.h"
#include "../components.h"
#include "impala/scene.h"

namespace dzone {
    void DestructionSystem::Update(impala::IScene* scene) {
        // Implementation for updating destruction system
        auto entities = scene->GetEntitiesWithComponents<Destroying>();
        for (auto entity : entities) {
            scene->DestroyEntity(entity);
        }
    }
} // namespace dzone
