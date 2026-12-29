#pragma once

#include <vectorization.h>

namespace scenemodel
{
    using namespace vectorization;

    // Where a sun, a moon or a planet stands in the sky, seen from the scene
    struct CelestialPlace
    {
        // The unit direction towards it in the scene
        Float4 direction;
        // km
        Float distance;
        // Half of what it takes of the sky (degrees)
        Float angularRadius;
        // Above the horizon (below it negative) and from north towards east (within [0, 360)), in degrees
        Float elevation;
        Float azimuth;
    };
}
