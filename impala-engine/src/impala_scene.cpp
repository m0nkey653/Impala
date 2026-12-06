#include "impala_scene.h"
#include "impala/log.h"
#include "impala/transform.h"
#include "impala/ui.h"
#include "physics_system.h"
#include <cassert>

namespace impala {

    void ImpalaScene::OnComponentAddedInternal(EntityHandle entity, uint32_t typeId) {
        if (typeId == detail::ComponentTypeId<Transform2d>()) {
            TryAddComponent<WorldTransform2d>(entity);
            TryAddComponent<PreviousTransform2d>(entity);
            _transform2dOrder.push_back(entity);
        }
        if (typeId == detail::ComponentTypeId<UiTransform>()) {
            TryAddComponent<ScreenUiTransform>(entity);
            _uiDirty = true;
        }
    }

    EntityHandle ImpalaScene::CreateEntity(const char* name) {
        for (size_t i = 0; i < _entities.size(); ++i) {
            auto e = &_entities[i];
            if (!e->isActive) {
                e->isActive = true;
                return EntityHandle{e->id, e->generation};
            }
        }
        Entity entity{
            .id = static_cast<uint32_t>(_entities.size()), .generation = 0, .isActive = true};
        _entities.push_back(entity);
        return EntityHandle{entity.id, entity.generation};
    }
    EntityHandle ImpalaScene::CreateEntity(const char* name, EntityHandle parent) {
        auto handle = CreateEntity(name);

        if (parent != EntityHandle::Invalid()) {
            LinkEntity(parent, handle);
        }
        return handle;
    }

    EntityHandle ImpalaScene::CreateEntity(const char* name, math::Vec2 position, float rotation) {
        auto handle = CreateEntity(name);
        // Transform2d automatically adds Previous and World transform components
        auto& t = AddComponent<Transform2d>(handle);
        TeleportEntity(handle, position, rotation);
        return handle;
    }

    EntityHandle ImpalaScene::CreateEntity(const char* name, math::Vec2 position, float rotation,
                                           EntityHandle parent) {
        auto handle = CreateEntity(name);
        // Transform2d automatically adds Previous and World transform components
        auto& t = AddComponent<Transform2d>(handle);
        if (parent != EntityHandle::Invalid()) {
            LinkEntity(parent, handle);
        }
        TeleportEntity(handle, position, rotation);
        return handle;
    }

    void ImpalaScene::LinkEntity(EntityHandle parent, EntityHandle child) {
        if (!IsAlive(parent) || !IsAlive(child)) {
            impala::log::Debug(
                impala::log::LogCategory::Scene,
                "Cannot link entities: one or both are not alive or invalid - child={} - parent={}",
                child, parent);
            return; // normal "no entity"
        }
        if (parent == child) {
            impala::log::Error(impala::log::LogCategory::Scene,
                               "Cannot link entity to itself - entity={}", parent);
            return;
        }

        // walk the entity hierarchy to ensure no cycles are created
        auto current = parent;
        while (current != EntityHandle::Invalid()) {
            if (current == child) {
                impala::log::Error(
                    impala::log::LogCategory::Scene,
                    "Cannot link entities: would create a cycle - child={} - parent={}", child,
                    parent);
                return;
            }
            auto* currentChild = GetComponent<Child>(current);
            if (!currentChild) {
                break;
            }
            current = currentChild->parent;
        }

        // don't initialize with a value here - test if existing has this parent
        auto& c = GetOrAddComponent<Child>(child, {});
        if (c.parent == parent) {
            return; // already a child
        }

        auto& p = GetOrAddComponent<Parent>(parent, {});
        auto lastChild = GetComponent<Child>(p.lastChild);
        if (p.firstChild != EntityHandle::Invalid() && !lastChild) {
            impala::log::Error(impala::log::LogCategory::Scene,
                               "Last child component missing - parent={}", parent);
            assert(false && "Last child must exist");
            return; // cannot proceed without last child component
        }

        if (c.parent != EntityHandle::Invalid()) {
            UnlinkEntity(child);
        }
        c.parent = parent;
        if (p.firstChild == EntityHandle::Invalid()) {
            p.firstChild = child;
            p.lastChild = child;
        } else {
            lastChild->nextSibling = child;
            c.prevSibling = p.lastChild;
            p.lastChild = child;
        }
        p.childCount++;
        _transform2dDirty = true;
        _uiDirty = true;
    }

    void ImpalaScene::UnlinkEntity(EntityHandle child) {
        if (!IsAlive(child)) {
            impala::log::Debug(impala::log::LogCategory::Scene,
                               "Cannot unlink entity: not alive - child={}", child);
            return; // normal "no entity"
        }
        auto* c = GetComponent<Child>(child);
        if (!c) {
            impala::log::Debug(impala::log::LogCategory::Scene,
                               "Cannot unlink entity: not a child - child={}", child);
            return; // no child component to unlink
        }
        if (c->parent == EntityHandle::Invalid()) {
            impala::log::Debug(impala::log::LogCategory::Scene,
                               "Cannot unlink entity: child has no parent - child={}", child);
            return; // no parent to unlink from
        }
        auto* p = GetComponent<Parent>(c->parent);
        if (!p) {
            // log error here because child was added, but parent wasn't properly linked
            impala::log::Error(impala::log::LogCategory::Scene,
                               "Cannot unlink entity: parent component missing - child={}", child);
            assert(false && "Parent component must exist for the child entity");
            return;
        }

        if (p->firstChild == child) {
            p->firstChild = c->nextSibling;
            if (p->firstChild == EntityHandle::Invalid()) {
                p->lastChild = EntityHandle::Invalid();
            }
            auto sibling = GetComponent<Child>(c->nextSibling);
            if (sibling) {
                sibling->prevSibling = EntityHandle::Invalid();
            }
        } else {
            auto prev = c->prevSibling;
            auto next = c->nextSibling;

            if (prev != EntityHandle::Invalid()) {
                auto* prevComponent = GetComponent<Child>(prev);
                if (prevComponent) {
                    prevComponent->nextSibling = next;
                }
            }
            if (next != EntityHandle::Invalid()) {
                auto* nextComponent = GetComponent<Child>(next);
                if (nextComponent) {
                    nextComponent->prevSibling = prev;
                }
            }
            if (p->lastChild == child) {
                p->lastChild = c->prevSibling;
            }
        }
        if (p->childCount == 0) {
            impala::log::Error(impala::log::LogCategory::Scene,
                               "Parent child count was zero when it had children - parent={}",
                               c->parent);
            assert(false && "Parent child count was zero when it had children");
        } else {
            p->childCount--;
        }

        c->parent = EntityHandle::Invalid();
        c->prevSibling = EntityHandle::Invalid();
        c->nextSibling = EntityHandle::Invalid();
        _transform2dDirty = true;
        _uiDirty = true;
    }

    void ImpalaScene::OrderTransform2dComponentPool() {
        if (!_transform2dDirty) {
            return;
        }

        _transform2dOrder.clear();

        auto entities = GetEntitiesWithComponents<impala::WorldTransform2d>();
        // get counts based on Transform2ds
        _transform2dOrder.reserve(entities.size());

        for (auto& entity : entities) {
            // Perform any necessary ordering logic for each entity here
            if (!GetComponent<Child>(entity)) {
                // i am a root entity (no child component)
                _transform2dOrder.push_back(entity);
            }
        }
        for (size_t i = 0; i < _transform2dOrder.size(); ++i) {
            auto entityId = _transform2dOrder[i];
            if (const auto* p = GetComponent<Parent>(entityId)) {
                auto child = p->firstChild;
                while (child != EntityHandle::Invalid()) {
                    _transform2dOrder.push_back(child);
                    const auto* c = GetComponent<Child>(child);
                    child = c ? c->nextSibling : EntityHandle::Invalid();
                }
            }
        }
        _transform2dDirty = false;
    }

    void ImpalaScene::PushChildrenToStackReversed(Parent* parent) {
        auto child = parent ? parent->lastChild : EntityHandle::Invalid();
        while (child != EntityHandle::Invalid()) {
            _orderScratch.push_back(child);
            const auto* c = GetComponent<Child>(child);
            child = c ? c->prevSibling : EntityHandle::Invalid();
        }
    }

    void ImpalaScene::OrderUiComponentPool() {
        if (!_uiDirty) {
            return;
        }

        _uiOrder.clear();

        auto canvases = GetEntitiesWithComponents<impala::Canvas>();
        // get count based on UiTransforms
        _uiOrder.reserve(ComponentCount<UiTransform>());

        for (auto& canvas : canvases) {
            // Canvases are always root elements
            // but the can be children to worldTransforms like a ship
            auto parent = GetComponent<Parent>(canvas);
            PushChildrenToStackReversed(parent);
            while (!_orderScratch.empty()) {
                auto entity = _orderScratch.back();
                _orderScratch.pop_back();
                if (EntityHasComponents<UiTransform>(entity)) {
                    _uiOrder.push_back(entity);
                }
                parent = GetComponent<Parent>(entity);
                PushChildrenToStackReversed(parent);
            }
        }
        _uiDirty = false;
    }

    void ImpalaScene::DestroyEntity(EntityHandle entity) {
        if (!IsAlive(entity)) {
            return; // normal "no entity"
        }
        if (!_entities[entity.id].isBeingDestroyed) {
            _destroyedEntities.push_back(entity);
            _entities[entity.id].isBeingDestroyed = true;
        }
    }

    void ImpalaScene::FlushDestroyedEntities() {
        if (!_destroyedEntities.empty()) {
            _transform2dDirty = true;
            _uiDirty = true;
        }
        // traverse all children of destroyed entities to be destroyed as well
        for (size_t i = 0; i < _destroyedEntities.size(); ++i) {
            auto p = GetComponent<Parent>(_destroyedEntities[i]);
            if (p) {
                if (p->firstChild == EntityHandle::Invalid()) {
                    continue;
                }
                auto child = p->firstChild;
                if (!_entities[child.id].isBeingDestroyed) {
                    _destroyedEntities.push_back(child);
                    _entities[child.id].isBeingDestroyed = true;
                }
                auto c = GetComponent<Child>(child);
                while (c && c->nextSibling != EntityHandle::Invalid()) {
                    child = c->nextSibling;
                    if (!_entities[child.id].isBeingDestroyed) {
                        _destroyedEntities.push_back(child);
                        _entities[child.id].isBeingDestroyed = true;
                    }
                    c = GetComponent<Child>(child);
                }
                if (!c) {
                    impala::log::Error(impala::log::LogCategory::Scene,
                                       "Child component missing for entity child={}", child);
                    assert(false && "Child component missing for entity");
                }
            }
        }

        // pass through all the roots and unlink them from their surviving parents
        for (auto& entity : _destroyedEntities) {
            auto c = GetComponent<Child>(entity);
            if (c && c->parent != EntityHandle::Invalid() &&
                !_entities[c->parent.id].isBeingDestroyed) {
                UnlinkEntity(entity);
            }
        }

        // reset each entity in the list, they've been unlinked from survivors
        // and children have all been marked for destruction
        for (auto entity : _destroyedEntities) {
            auto e = &_entities[entity.id];
            if (e->generation != entity.generation || !e->isActive)
                continue;

            e->isActive = false;
            e->generation++;
            e->isBeingDestroyed = false;

            for (uint32_t i = 0; i < 64; ++i) {
                if (e->componentMask.test(i)) {
                    _componentPools[i]->Remove(entity);
                }
            }

            e->componentMask.reset();
        }
        _destroyedEntities.clear();
    }

    bool ImpalaScene::EntityHasComponentsInternal(EntityHandle entity,
                                                  std::bitset<64> required) const {
        if (!IsAlive(entity)) {
            return false;
        }
        auto e = &_entities[entity.id];
        return (e->componentMask & required) == required;
    }

    void ImpalaScene::GetEntitiesWithMaskInternal(std::bitset<64> required,
                                                  std::vector<EntityHandle>& out) {
        for (auto& entity : _entities) {
            if (!entity.isActive) {
                continue;
            }
            if ((entity.componentMask & required) == required) {
                EntityHandle handle{entity.id, entity.generation};
                out.push_back(handle);
            }
        }
    }

    void ImpalaScene::TeleportEntity(EntityHandle entity, math::Vec2 position, float rotation) {
        if (!IsAlive(entity)) {
            return; // normal "no entity"
        }

        auto* transform = GetComponent<Transform2d>(entity);
        if (transform) {
            transform->position = position;
            impala::SetRotationDegrees(*transform, rotation);
            auto* previous = GetComponent<PreviousTransform2d>(entity);
            if (previous) {
                previous->transform = *transform;
            }
        }
    }

    void ImpalaScene::SetRotation(EntityHandle entity, float rotation) {
        if (!IsAlive(entity)) {
            return; // normal "no entity"
        }

        auto* transform = GetComponent<Transform2d>(entity);
        if (transform) {
            transform->rotation = rotation;
        }
    }

    const Transform2d* ImpalaScene::GetWorldTransform(EntityHandle entity) {
        if (!IsAlive(entity)) {
            return nullptr; // normal "no entity"
        }

        auto* world = GetComponent<WorldTransform2d>(entity);
        if (world) {
            return &world->transform;
        }
        return nullptr;
    }

    void ImpalaScene::ComputeWorldTransforms() {
        // assure component pools are ordered before computing world transforms
        OrderTransform2dComponentPool();

        for (size_t i = 0; i < _transform2dOrder.size(); i++) {
            auto entity = _transform2dOrder[i];

            auto t = GetComponent<impala::Transform2d>(entity);
            auto w = GetComponent<impala::WorldTransform2d>(entity);
            assert(t && w && "Entity with Transform2d is missing WorldTransform2d component");
            if (!t || !w) {
                continue; // skip entities missing required components
            }
            if (const auto* c = GetComponent<Child>(entity)) {
                auto pw = GetComponent<WorldTransform2d>(c->parent);
                assert(pw && "Child entity has a parent but parent is missing WorldTransform2d "
                             "component");
                if (pw) {
                    if (pw->transform.rotation != 0.0f) {
                        w->transform.position = impala::math::RotateAroundPointDegrees(
                            pw->transform.position + t->position, pw->transform.position,
                            pw->transform.rotation);
                    } else {
                        w->transform.position = pw->transform.position + t->position;
                    }
                    w->transform.rotation = t->rotation + pw->transform.rotation;
                } else {
                    // Parent is missing WorldTransform2d, fallback to local transform
                    w->transform = *t;
                }
            } else {
                w->transform = *t;
            }
        }
    }

    void ImpalaScene::ComputeScreenUiTransforms() {
        OrderUiComponentPool();

        for (size_t i = 0; i < _uiOrder.size(); i++) {
            auto entity = _uiOrder[i];
            // Compute screen UI transforms for the entity here

            auto t = GetComponent<impala::UiTransform>(entity);
            auto s = GetComponent<impala::ScreenUiTransform>(entity);
            assert(t && s && "Entity with UiTransform is missing ScreenUiTransform component");
            if (!t || !s) {
                continue; // skip entities missing required components
            }
            if (const auto* c = GetComponent<Child>(entity)) {
                auto pw = GetComponent<ScreenUiTransform>(c->parent);
                // some parents are canvas roots and may not have ScreenUiTransform component
                if (pw) {
                    // Compute screen UI transform relative to parent
                    s->position = pw->position + t->position;
                    s->size = t->size;
                } else {
                    // Parent is missing ScreenUiTransform, fallback to local transform
                    s->position = t->position;
                    s->size = t->size;
                }
            } else {
                s->position = t->position;
                s->size = t->size;
            }
        }
    }

    void ImpalaScene::SavePreviousTransforms(impala::ImpalaScene* scene) {
        auto entities = scene->GetEntitiesWithComponents<impala::WorldTransform2d,
                                                         impala::PreviousTransform2d>();
        for (const auto& entity : entities) {
            auto w = scene->GetComponent<impala::WorldTransform2d>(entity);
            auto prev = scene->GetComponent<impala::PreviousTransform2d>(entity);
            assert(w && prev &&
                   "Entity is missing WorldTransform2d or PreviousTransform2d "
                   "component");
            prev->transform = w->transform;
        }
    }

    bool ImpalaScene::IsAlive(EntityHandle entity) const {
        if (!entity.IsValid()) {
            return false; // normal "no entity"
        }
        assert(entity.id < _entities.size() && "EntityHandle id out of range");
        if (entity.id >= _entities.size()) {
            return false; // release: no crash
        }
        const Entity& e = _entities[entity.id];
        return e.isActive && e.generation == entity.generation; // stale handle → false
    }

    void ImpalaScene::SetComponentBitInternal(impala::EntityHandle entity, uint32_t typeId) {
        if (!IsAlive(entity)) {
            return; // normal "no entity"
        }
        if (typeId >= _componentPools.size()) {
            return; // no such pool
        }
        _entities[entity.id].componentMask.set(typeId);
    }

    impala::detail::IComponentPool* ImpalaScene::GetPoolInternal(uint32_t typeId) {
        if (typeId >= _componentPools.size()) {
            return nullptr;
        }
        return _componentPools[typeId].get();
    }

    impala::detail::IComponentPool* ImpalaScene::AddPoolInternal(
        uint32_t typeId, std::unique_ptr<impala::detail::IComponentPool,
                                         std::default_delete<impala::detail::IComponentPool>>
                             pool) {
        assert(typeId < 64 && "typeId out of range");
        if (typeId >= _componentPools.size()) {
            _componentPools.resize(typeId + 1);
        }
        _componentPools[typeId] = std::move(pool);
        return _componentPools[typeId].get();
    }

} // namespace impala
