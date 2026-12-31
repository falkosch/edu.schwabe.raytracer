#pragma once

#include <vectorization.h>

namespace raytracer
{
    using namespace vectorization;

    struct SpectralContext;

    struct BackgroundQuery
    {
        Float4 direction;
        const SpectralContext& spectralContext;

        // The angle (radians) over which an image of the background is filtered, 0 for its light in the direction alone
        Float spread{};

        // Whether the ray gathers the background's light for a surface or a fog (a shadow ray, a diffuse or a glossy
        // ray): of stars it takes the glow that they add up to, which it could only find by chance
        bool gathersLight{};

        // Where the ray starts, in metres above the ground (y)
        Float4 from{Zero<Float4>()};
    };
}
