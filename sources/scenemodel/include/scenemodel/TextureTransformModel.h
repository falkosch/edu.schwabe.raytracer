#pragma once

#include "Vector2.h"

namespace scenemodel
{
    using namespace vectorization;

    // How an object's textures lie on it: scaled, rotated by the angle in degrees and shifted, in texture coordinates
    struct TextureTransformModel
    {
        Vector2 scale{1.f, 1.f};
        Float rotation{};
        Vector2 translation{};

        bool operator==(const TextureTransformModel&) const = default;
    };
}
