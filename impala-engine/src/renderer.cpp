#include "renderer.h"
#include "assets/asset_database.h"
#include "impala/colliders.h"
#include "impala/math.h"
#include "impala/sprite.h"
#include "impala/transform.h"
#include "impala/ui.h"
#include "impala_scene.h"
#include "physics_system.h"
#include "texture.h"

namespace impala {

    void Renderer::DrawLine(impala::math::Vec2 start, impala::math::Vec2 end, impala::Color color) {
        SDL_SetRenderDrawColorFloat(_renderer.get(), color.r, color.g, color.b, color.a);
        SDL_RenderLine(_renderer.get(), start.x, start.y, end.x, end.y);
    }

    void Renderer::DrawCircle(impala::math::Vec2 position, float radius, impala::Color color,
                              float startAngle, float endAngle) {
        const int segments = 60;
        SDL_SetRenderDrawColorFloat(_renderer.get(), color.r, color.g, color.b, color.a);

        SDL_FRect rects[segments];
        math::Vec2 point{0, -1};
        math::Vec2 prev = point;
        for (int i = 1; i <= segments; i++) {
            float angle = startAngle + (endAngle - startAngle) * (i / static_cast<float>(segments));
            impala::math::Vec2 current = math::RotateDegrees(point, angle);
            rects[i - 1] = {position.x + current.x * radius - 1,
                            position.y + current.y * radius - 1, 2, 2};
            prev = current;
        }
        SDL_RenderFillRects(_renderer.get(), rects, segments);
    }

    void Renderer::DrawRectangle(impala::math::Vec2 topLeft, float width, float height,
                                 impala::Color color) {
        SDL_SetRenderDrawColorFloat(_renderer.get(), color.r, color.g, color.b, color.a);
        SDL_FRect rect = {topLeft.x, topLeft.y, width, height};
        SDL_RenderRect(_renderer.get(), &rect);
    }

    void Renderer::FillRectangle(impala::math::Vec2 topLeft, float width, float height,
                                 impala::Color color) {
        SDL_SetRenderDrawColorFloat(_renderer.get(), color.r, color.g, color.b, color.a);
        SDL_FRect rect = {topLeft.x, topLeft.y, width, height};
        SDL_RenderFillRect(_renderer.get(), &rect);
    }

    void Renderer::RenderWorldSprites(impala::ImpalaScene* scene,
                                      impala::AssetDatabase* assetDatabase, float alpha) {
        auto entities =
            scene->GetEntitiesWithComponents<impala::SpriteRenderer, impala::WorldTransform2d,
                                             impala::PreviousTransform2d>();
        for (const auto& entity : entities) {
            auto r = scene->GetComponent<impala::SpriteRenderer>(
                impala::EntityHandle{entity.id, entity.generation});
            auto w = scene->GetComponent<impala::WorldTransform2d>(
                impala::EntityHandle{entity.id, entity.generation});
            auto pt = scene->GetComponent<impala::PreviousTransform2d>(
                impala::EntityHandle{entity.id, entity.generation});

            auto position = w->transform.position;
            position =
                pt->transform.position + (w->transform.position - pt->transform.position) * alpha;
            auto rotation =
                impala::math::LerpAngle(pt->transform.rotation, w->transform.rotation, alpha);

            auto sprite = assetDatabase->GetSprite(r->sprite);
            auto texture = assetDatabase->GetTexture(sprite.textureHandle);
            assert(texture && "Failed to get texture for sprite");
            if (!texture) {
                impala::log::Error(impala::log::LogCategory::Engine,
                                   "Texture not found for sprite: {}", sprite.textureHandle);
                continue;
            }

            SDL_FRect srcRect = sprite.rect.ToSDLFRect();
            auto p = r->pivot.value_or(sprite.pivot);
            SDL_FPoint pivot = {(1 + p.x) * sprite.rect.width * 0.5f,
                                (1 + p.y) * sprite.rect.height * 0.5f};
            impala::math::Vec2 topLeft = position - impala::math::Vec2{pivot.x, pivot.y};
            SDL_FRect dstRect = {topLeft.x, topLeft.y, srcRect.w, srcRect.h};

            bool result = false;
            if (rotation != 0) {
                result = SDL_RenderTextureRotated(_renderer.get(), texture->GetTexture(), &srcRect,
                                                  &dstRect, rotation, &pivot, SDL_FLIP_NONE);
            } else {
                result =
                    SDL_RenderTexture(_renderer.get(), texture->GetTexture(), &srcRect, &dstRect);
            }
            if (!result) {
                impala::log::Error(impala::log::LogCategory::Engine, "Failed to render texture: {}",
                                   SDL_GetError());
            }

            // Debug render transforms
            float px = std::round(position.x);
            float py = std::round(position.y);
            FillRectangle({px - 2.0f, py - 2.0f}, 4.0f, 4.0f, impala::color::Red());
            DrawRectangle({px - 4.0f, py - 4.0f}, 8.0f, 8.0f, impala::color::White());

            // Debug render colliders for the entity
            auto c = scene->GetComponent<impala::Collider>(
                impala::EntityHandle{entity.id, entity.generation});
            if (!c)
                continue;
            for (auto i = 0; i < c->colliders.size(); ++i) {
                auto& shape = c->colliders[i];
                auto absolutePosition =
                    position + impala::math::RotateDegrees(shape.offset, rotation);
                // Render collider shapes here if needed
                std::visit(impala::utility::Overloaded{
                               [shape, absolutePosition, this](const CircleCollider& c) {
                                   DrawCircle(absolutePosition, c.radius, impala::color::Red());
                               },
                               [shape, absolutePosition, this](const AABBCollider& a) {
                                   DrawRectangle(absolutePosition - a.halfExtents,
                                                 a.halfExtents.x * 2, a.halfExtents.y * 2,
                                                 impala::color::Red());
                               },
                               [shape, absolutePosition, this](const CapsuleCollider& cap) {
                                   //    this->DrawCapsule(absolutePosition, cap.radius,
                                   //                      cap.halfLength, cap.rotation,
                                   //                      impala::color::Red());
                               }},
                           shape.shape);
            }
        }
    }

    void Renderer::RenderCanvases(impala::ImpalaScene* scene, impala::AssetDatabase* assetDatabase,
                                  float alpha) {
        // Implement canvas rendering logic here
        auto& uiOrder = scene->GetUiOrder();
        for (size_t i = 0; i < uiOrder.size(); i++) {
            auto entity = uiOrder[i];
            if (!scene->EntityHasComponents<impala::ScreenUiTransform, impala::UiImage>(entity))
                continue;

            // impala::log::Debug(impala::log::LogCategory::Engine, "Rendering UI entity: {}",
            //                    entity.id);
            auto screenTransform = scene->GetComponent<impala::ScreenUiTransform>(entity);
            auto uiImage = scene->GetComponent<impala::UiImage>(entity);
            assert(screenTransform && uiImage &&
                   "UiTransform and UiImage components should not be null");

            if (!screenTransform || !uiImage) {
                continue;
            }

            auto s = uiImage->sprite;
            auto sprite = assetDatabase->GetSprite(s);
            auto texture = assetDatabase->GetTexture(sprite.textureHandle);
            assert(texture && "Failed to get texture for sprite");
            if (!texture) {
                impala::log::Error(impala::log::LogCategory::Engine,
                                   "Texture not found for sprite: {}", sprite.textureHandle);
                continue;
            }

            SDL_FRect srcRect = sprite.rect.ToSDLFRect();

            if (uiImage->color.a < 1.0f) {
                SDL_SetTextureAlphaModFloat(texture->GetTexture(), uiImage->color.a);
            }

            bool result = true;
            switch (uiImage->mode) {
            case impala::UiImageMode::Stretch: {
                auto c = scene->GetComponent<Child>(entity);
                auto p = c->parent;
                auto pt = scene->GetComponent<impala::ScreenUiTransform>(p);
                SDL_FRect dstRect = {screenTransform->position.x, screenTransform->position.y,
                                     static_cast<float>(pt->size.x),
                                     static_cast<float>(pt->size.y)};
                result =
                    SDL_RenderTexture(_renderer.get(), texture->GetTexture(), &srcRect, &dstRect);
                break;
            }
            case impala::UiImageMode::Sliced9: {
                auto c = scene->GetComponent<Child>(entity);
                assert(c && "Child component should not be null");
                auto p = c->parent;
                assert(p != EntityHandle::Invalid() && "Parent entity should not be invalid");
                auto pt = scene->GetComponent<impala::ScreenUiTransform>(p);
                assert(pt && "Parent ScreenUiTransform should not be null");
                SDL_FRect dstRect = {screenTransform->position.x, screenTransform->position.y,
                                     static_cast<float>(pt->size.x),
                                     static_cast<float>(pt->size.y)};
                result = SDL_RenderTexture9Grid(
                    _renderer.get(), texture->GetTexture(), &srcRect, uiImage->slice9Border.left,
                    uiImage->slice9Border.right, uiImage->slice9Border.top,
                    uiImage->slice9Border.bottom, 1.0f, &dstRect);

                // impala::log::Debug(
                //     impala::log::LogCategory::Engine,
                //     "Rendering 9-sliced UI entity: {} - srcRect={} {} {} {} dstRect={} {} {} {}",
                //     entity, srcRect.x, srcRect.y, srcRect.w, srcRect.h, dstRect.x, dstRect.y,
                //     dstRect.w, dstRect.h);
                break;
            }
            case impala::UiImageMode::Simple: {
                SDL_FRect dstRect = {screenTransform->position.x, screenTransform->position.y,
                                     static_cast<float>(sprite.rect.width),
                                     static_cast<float>(sprite.rect.height)};
                result =
                    SDL_RenderTexture(_renderer.get(), texture->GetTexture(), &srcRect, &dstRect);
                break;
            }
            }

            if (!result) {
                impala::log::Error(impala::log::LogCategory::Engine,
                                   "Failed to render UI texture: {}", SDL_GetError());
            }
            if (uiImage->color.a < 1.0f) {
                SDL_SetTextureAlphaModFloat(texture->GetTexture(), 1.0f);
            }
        }
    }

    void Renderer::RenderFrame(impala::ImpalaScene* scene, impala::AssetDatabase* assetDatabase,
                               float alpha) {
        SDL_SetRenderDrawColor(_renderer.get(), 0, 0, 0, 255);
        SDL_RenderClear(_renderer.get());

        RenderWorldSprites(scene, assetDatabase, alpha);
        RenderCanvases(scene, assetDatabase, alpha);
    }

    void Renderer::RenderPresent() {
        SDL_RenderPresent(_renderer.get());
    }

} // namespace impala
