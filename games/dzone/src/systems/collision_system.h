#pragma once
#include "impala/colliders.h"
#include "impala/scene.h"
#include <span>

namespace dzone {

    class CollisionSystem {
    public:
        void Update(impala::IScene* scene, const std::span<impala::Collision2d>& collisions);
        void HandleCollision(impala::IScene* scene, const impala::Collision2d& collision);
    };
} // namespace dzone
