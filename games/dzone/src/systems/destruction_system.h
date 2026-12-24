#pragma once
#include "../components.h"
#include "impala/transform.h"

namespace impala {
    class IAssetDataBase;
    class IScene;
} // namespace impala

namespace dzone {

    struct SpawnSpriteData {
        SpawnSpriteEntry entry;
        impala::Transform2d transform;
    };

    class DestructionSystem {
    public:
        void Initialize(impala::IAssetDataBase* assetDatabase) { _assetDatabase = assetDatabase; }
        void Update(impala::IScene* scene);
        void CreateEntityForSpawn(SpawnSpriteData& data, impala::IScene* scene);

    private:
        std::vector<SpawnSpriteData> _spawnEntries;
        impala::IAssetDataBase* _assetDatabase;
    };
} // namespace dzone
