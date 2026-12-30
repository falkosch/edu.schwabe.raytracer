#pragma once

#include <vectorization.h>

namespace raytracer
{
    using namespace vectorization;

    // The noise at 8 points and how it changes there, per unit along each axis
    struct NoiseLanes
    {
        Float8 values;
        Float3x8 gradients;
    };
}
