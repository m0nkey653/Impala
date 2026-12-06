#pragma once
#include "impala/color.h"
#include "impala/handles.h"
#include "impala/math.h"

namespace impala {

    enum class CanvasType {
        // screen-space and always on top
        Overlay,
        // screen-space but relative to a viewport
        Viewport,
        WorldSpace
    };

    struct Canvas {
        uint32_t sortOrder = 0;
        CanvasType type = CanvasType::Overlay;
    };

    struct UiTransform {
        // relative to the top left of the parent (0, 0)
        impala::math::Vec2 position;
        impala::math::Vec2 size;
    };

    struct ScreenUiTransform {
        // relative to the top left of the screen (0, 0)
        impala::math::Vec2 position;
        impala::math::Vec2 size;
    };

    enum class UiImageMode { Simple, Stretch, Sliced9 };
    struct Slice9Border {
        float left = 0.0f;
        float right = 0.0f;
        float top = 0.0f;
        float bottom = 0.0f;
    };

    struct UiImage {
        SpriteHandle sprite = {};
        UiImageMode mode = UiImageMode::Stretch;
        Slice9Border slice9Border = {};
        impala::Color color = impala::color::White();
    };

} // namespace impala
