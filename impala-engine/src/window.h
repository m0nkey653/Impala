#pragma once
#include "impala/game.h"
#include "impala/math.h"
#include <SDL3/SDL.h>

namespace impala {
    namespace detail {
        struct WindowDeleter {
            void operator()(SDL_Window* window) const { SDL_DestroyWindow(window); }
        };
    } // namespace detail
    class Window : public IWindow {
    public:
        Window(SDL_Window* sdlWindow) : _sdlWindow(sdlWindow) {}
        ~Window() = default;

        impala::math::Vec2Int GetScreenSize() const override {
            int w, h;
            SDL_GetWindowSize(_sdlWindow.get(), &w, &h);
            return impala::math::Vec2Int{static_cast<uint32_t>(w), static_cast<uint32_t>(h)};
        };

    private:
        std::unique_ptr<SDL_Window, detail::WindowDeleter> _sdlWindow;
    };
} // namespace impala
