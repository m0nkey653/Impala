#include "dzone.h"
#include "dzone_assets.h"
#include "impala/game.h"
#include "impala/log.h"
#include "impala/physics.h"
#include "impala/sprite.h"
#include "impala/ui.h"
#include "systems/destruction_system.h"
#include "systems/lifetime_system.h"
#include "systems/movement_system.h"
#include "systems/weapons_system.h"

namespace dzone {

    void DzoneGame::Init(impala::GameContext* context) {
        impala::log::Debug(impala::log::LogCategory::Game, "Initializing Dzone game");

        auto* assetDataBase = context->assetDataBase;
        _destructionSystem.Initialize(assetDataBase);
        _activeScene = context->sceneManager->CreateScene();

        assetDataBase->AddSpriteAtlas(dzone::KENNEY_SPACE_SHOOTER_SPRITE_ATLAS);
        assetDataBase->AddSpriteAtlas(dzone::KENNEY_SPACE_SHOOTER_DEBRIS_ATLAS);

        // test of loading a sliced sprite
        auto testCanvas = _activeScene->CreateEntity("test-panel");
        auto& testCanvasComponent = _activeScene->AddComponent<impala::Canvas>(testCanvas);
        testCanvasComponent.type = impala::CanvasType::Overlay;
        auto testPanel = _activeScene->CreateEntity("test-panel", testCanvas);
        auto& testPanelTransform = _activeScene->AddComponent<impala::UiTransform>(testPanel);
        testPanelTransform.position = {0.0f, 0.0f};
        testPanelTransform.size = {static_cast<float>(context->window->GetScreenSize().x) / 16,
                                   static_cast<float>(context->window->GetScreenSize().y) / 2};
        auto testUiImageEntity = _activeScene->CreateEntity("test-ui-image", testPanel);
        auto& testUiImageTransform =
            _activeScene->AddComponent<impala::UiTransform>(testUiImageEntity);
        testUiImageTransform.position = {0.0f, 0.0f};
        auto& testUiImage = _activeScene->AddComponent<impala::UiImage>(testUiImageEntity);
        testUiImage.color = {1.0f, 1.0f, 1.0f, 0.5f};
        auto buttonBlueSprite = assetDataBase->GetSprite(KENNEY_SPACE_SHOOTER_BUTTON_BLUE);
        testUiImage.sprite = buttonBlueSprite;
        testUiImage.mode = impala::UiImageMode::Sliced9;
        testUiImage.slice9Border = {13, 13, 13, 13};

        auto& p1 = _players.AddPlayer("Player 1", context, _activeScene);
        p1.TeleportPositionAndRotation({200.0f, 200.0f}, 120.0f, _activeScene);

        auto& p2 = _players.AddPlayer("Player 2", context, _activeScene);
        p2.TeleportPositionAndRotation({1600.0f, 800.0f}, -45.0f, _activeScene);

        auto asteroidSprite =
            assetDataBase->GetSprite(dzone::KENNEY_SPACE_SHOOTER_METEOR_BROWN_BIG_1);
        assetDataBase->LoadSpriteTexture(asteroidSprite);
        auto m = _activeScene->CreateEntity("meteor", {600.0f, 100.0f}, 0.0f);
        auto& v = _activeScene->AddComponent<impala::Velocity2d>(m);
        v.velocity = {10.0f, 2.0f};
        v.angularVelocity = 30.0f;
        auto& renderer = _activeScene->AddComponent<impala::SpriteRenderer>(m);
        renderer.sprite = asteroidSprite;

        auto satHolder = _activeScene->CreateEntity("sat_holder", {0.0f, 0.0f}, 0.0f, m);
        auto& vSat = _activeScene->AddComponent<impala::Velocity2d>(satHolder);
        vSat.angularVelocity = -60.0f;

        auto asteroidSpriteTiny =
            assetDataBase->GetSprite(dzone::KENNEY_SPACE_SHOOTER_METEOR_BROWN_MED_1);
        assetDataBase->LoadSpriteTexture(asteroidSpriteTiny);
        auto mTiny = _activeScene->CreateEntity("meteor_tiny", {90.0f, 0.0f}, 0.0f, satHolder);
        auto& vTiny = _activeScene->AddComponent<impala::Velocity2d>(mTiny);
        vTiny.angularVelocity = 90.0f;
        auto& rendererTiny = _activeScene->AddComponent<impala::SpriteRenderer>(mTiny);
        rendererTiny.sprite = asteroidSpriteTiny;
    }

    void DzoneGame::FixedUpdate(impala::GameContext* context, float dt) {
        for (uint32_t i = 0; i < _players.PlayerCount(); ++i) {
            _players[i].UpdateControls(dt, _activeScene);
        }
        _movementSystem.Update(dt, _activeScene, context);
        _weaponsSystem.Update(dt, _activeScene, context);
        _lifetimeSystem.Update(_activeScene, dt);
        _destructionSystem.Update(_activeScene);
    }

    void DzoneGame::OnCollisions(impala::IScene* scene,
                                 const std::span<impala::Collision2d>& collisions) {
        _collisionSystem.Update(scene, collisions);
        _destructionSystem.Update(scene);
    }

    void DzoneGame::Update(impala::GameContext* context, float dt) {}

    void DzoneGame::Render(impala::GameContext* context) {
        // Render game here
    }

    void DzoneGame::OnEvent(const impala::GameEvent& event) {
        // Handle game events here
    }

    void DzoneGame::OnGamepadConnected(impala::GamepadHandle handle) {
        impala::log::Debug(impala::log::LogCategory::Game, "Gamepad connected: {}", handle);
        _players.AddGamepadToPlayer(handle);
    }

    void DzoneGame::OnGamepadDisconnected(impala::GamepadHandle handle) {
        impala::log::Debug(impala::log::LogCategory::Game, "Gamepad disconnected: {}", handle);
        _players.RemoveGamepadFromPlayer(handle);
    }

    void DzoneGame::Shutdown() {
        // Cleanup code here
    }

} // namespace dzone
