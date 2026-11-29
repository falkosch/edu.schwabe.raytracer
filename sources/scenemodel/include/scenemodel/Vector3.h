#pragma once

#include <vectorization.h>

#include <array>

namespace scenemodel
{
    using namespace vectorization;

    // Three plain values of the scene model (a position, a scale, angles, colour components): comparable with ==,
    // unlike Float3
    using Vector3 = std::array<Float, 3>;
}
