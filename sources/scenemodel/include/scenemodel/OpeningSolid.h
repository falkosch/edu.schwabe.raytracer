#pragma once

#include <raytracing/shading/PhotometricSolidKind.h>
#include <vectorization.h>

namespace scenemodel
{
    using namespace vectorization;

    // A photometric light's opening with a height, in the light's frame: the kind of solid, its half sizes along the
    // light's side u, its axis and its side v (w 0), and how its form (a round box, a cylinder or a sphere from -1 to
    // 1, openingSolidForm) is placed: its scale and its rotation in degrees, as objects rotate
    struct OpeningSolid
    {
        raytracer::PhotometricSolidKind kind{raytracer::PhotometricSolidKind::None};
        Float4 halfSizes;
        Float3 scale;
        Float3 rotation;
    };
}
