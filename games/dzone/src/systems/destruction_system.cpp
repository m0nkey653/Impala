#include "destruction_system.h"
#include "../components.h"
#include "impala/asset_database.h"
#include "impala/log.h"
#include "impala/physics.h"
#include "impala/scene.h"
#include "impala/sprite.h"

namespace dzone {

    void DestructionSystem::CreateEntityForSpawn(SpawnSpriteData& data, impala::IScene* scene) {
        if (!_assetDatabase) {
            impala::log::Error(impala::log::LogCategory::Game,
                               "Asset database not initialized in DestructionSystem");
            return;
        }

        // Implementation for creating an entity for the spawn sprite
        auto spawnPosition = data.transform.position + data.entry.offset;
        auto spawnRotation = data.transform.rotation + data.entry.rotation;

        auto entity = scene->CreateEntity("spawn_sprite", spawnPosition, spawnRotation);
        auto sprite = _assetDatabase->GetSprite(data.entry.spritePath);

        // auto sprite = _assetDatabase->GetSprite(data.entry.spritePath);
        scene->AddComponent<impala::Transform2d>(entity, {spawnPosition, spawnRotation, 1.0f});
        scene->AddComponent<impala::Velocity2d>(
            entity, {data.entry.initialVelocity, data.entry.angularVelocity});
        scene->AddComponent<impala::SpriteRenderer>(entity, {sprite});
    }

    void DestructionSystem::Update(impala::IScene* scene) {
        // Implementation for updating destruction system
        _spawnEntries.clear();
        auto entities = scene->GetEntitiesWithComponents<Destroying>();

        for (auto entity : entities) {
            if (scene->EntityHasComponents<SpawnSpriteOnDestroy>(entity)) {
                auto spawnSprite = scene->GetComponent<SpawnSpriteOnDestroy>(entity);
                auto transform = scene->GetComponent<impala::Transform2d>(entity);
                for (auto& entry : spawnSprite->entries) {
                    SpawnSpriteData data;
                    data.entry = entry;
                    data.transform = *transform;
                    _spawnEntries.push_back(data);
                }
            }
            scene->DestroyEntity(entity);
        }

        for (auto& data : _spawnEntries) {
            CreateEntityForSpawn(data, scene);
        }
    }
} // namespace dzone
