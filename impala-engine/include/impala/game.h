#pragma once

#include "impala/asset_database.h"
#include "impala/colliders.h"
#include "impala/gamepad.h"
#include "impala/keyboard.h"
#include "impala/scene_manager.h"

namespace impala {

    class IGameRenderer2D {
    public:
        virtual ~IGameRenderer2D() = default;
    };

    class IGameRenderer3D {
    public:
        virtual ~IGameRenderer3D() = default;
    };

    class IWindow {
    public:
        virtual ~IWindow() = default;
        virtual impala::math::Vec2Int GetScreenSize() const = 0;
    };

    typedef union GameEvent {

    } GameEvent;

    struct GameContext {
        ISceneManager* sceneManager;
        IGameRenderer2D* renderer2D;
        IGameRenderer3D* renderer3D;
        IAssetDataBase* assetDataBase;
        IGamepadCollection* gamepads;
        IKeyboard* keyboard;
        IWindow* window;
    };

    struct GameInfo {
        const char* name;
        const char* version;
        const char* iconPath;
    };

    class IGame {
    public:
        virtual ~IGame() = default;
        virtual GameInfo GetGameInfo() const = 0;
        virtual void Init(GameContext* context) = 0;
        // FixedUpdate(dt): simulation. Runs at a fixed rate, zero or more times per frame. Use it
        // for anything that changes the game state:
        // - Applying gameplay input: set velocities, turn, fire.
        // - AI and steering.
        // - Spawning and destroying entities.
        // - Gameplay timers and cooldowns (weapon reload, invulnerability).
        // - Responding to collisions: the engine delivers the step’s collision events after
        // detection.
        virtual void FixedUpdate(GameContext* context, float dt) = 0;
        // Update(dt): presentation. Runs once per frame with a variable dt. Use it for things that
        // only affect what the player sees and hears:
        // - UI, menus, HUD and the pause screen.
        // - The camera.
        // - Visual effects, particles and sprite animation.
        // - Audio.
        // - Debug keys and overlays.
        // Don’t change simulated state here (positions, velocities, health). It runs at a different
        // rate than the simulation, so it breaks determinism and interpolation.
        virtual void Update(GameContext* context, float dt) = 0;
        virtual void Render(GameContext* context) = 0;
        virtual void OnEvent(const GameEvent& event) = 0;

        // all collisions that occured in the current simulation step
        virtual void OnCollisions(impala::IScene* scene,
                                  const std::span<impala::Collision2d>& collisions) = 0;

        virtual void OnGamepadConnected(GamepadHandle handle) {}
        virtual void OnGamepadDisconnected(GamepadHandle handle) {}

        virtual void Shutdown() = 0;
    };

    IGame* CreateGame();
} // namespace impala
