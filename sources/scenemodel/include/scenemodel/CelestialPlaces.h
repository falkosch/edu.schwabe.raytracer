#pragma once

#include "CelestialBodyPlace.h"
#include "CelestialPlace.h"

#include <vector>

namespace scenemodel
{
    // Where the suns, moons and planets of a sky stand
    struct CelestialPlaces
    {
        // The first sun (BackgroundModel::sun), then the further ones
        std::vector<CelestialPlace, AlignedAllocator<CelestialPlace>> suns;
        // As BackgroundModel::bodies
        std::vector<CelestialBodyPlace, AlignedAllocator<CelestialBodyPlace>> bodies;
    };
}
