#pragma once

#include "CelestialPlace.h"

#include <vectorization.h>

#include <vector>

namespace scenemodel
{
    using namespace vectorization;

    // Where a moon or a planet stands in the sky, and how its suns stand about it
    struct CelestialBodyPlace
    {
        CelestialPlace place;
        // From the planet's middle (km)
        Float4 fromPlanet;
        // Its own axes in the scene, the matrix's columns: y its pole
        MFloat4x4 axes;
        // By the suns (CelestialPlaces::suns): the vector from it to the sun, the distance (km) in w
        std::vector<Float4, AlignedAllocator<Float4>> toSuns;
        // The share of its disc that the first sun lights: 1 full, 0 new
        Float lit;
        // The share of its disc that lies in the planet's shadow (a lunar eclipse), by the first sun
        Float inShadow;
    };
}
