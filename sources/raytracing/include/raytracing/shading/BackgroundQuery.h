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
    };
}
