#pragma once

#include <vectorization.h>

namespace scenemodel
{
    using namespace vectorization;

    // How an object's textures lie on it: scaled, rotated by the angle in degrees and shifted, in texture coordinates
    struct TextureTransformModel
    {
        Float2 scale{One<Float2>()};
        Float rotation{};
        Float2 translation{};

        // Compares every member (Float2's == yields a mask per component, so it can't be defaulted)
        [[nodiscard]] bool operator==(const TextureTransformModel& other) const noexcept;
    };
}
