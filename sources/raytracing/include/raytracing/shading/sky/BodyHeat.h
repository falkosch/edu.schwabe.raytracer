#pragma once

#include <vectorization.h>

namespace raytracer::sky
{
    using namespace vectorization;

    // What a ray of a thermal camera finds of a moon or a planet (CelestialBody::heat): its surface and its rings by
    // their temperatures (K) and the shares of the ray that see a black body of these, and the share that passes both
    struct BodyHeat
    {
        Float surface{};
        Float surfaceShare{};
        Float rings{};
        Float ringShare{};
        Float passed{One<Float>()};
    };
}
