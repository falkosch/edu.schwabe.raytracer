#pragma once

#include <vectorization.h>

#include <array>

namespace scenemodel
{
    using namespace vectorization;

    // Two plain values of the scene model (a texture's scale or translation, a range of angles): comparable with ==,
    // unlike Float2
    using Vector2 = std::array<Float, 2>;
}
