#pragma once

#include "FogRow.h"

#include "../PerLightShadowCache.h"

#include <vector>

namespace raytracer
{
    // What a thread keeps for the fog between its rays: the lights' last occluders as the fog's shadow rays found them
    // (apart from the surfaces', whose shadow rays start elsewhere: each would drop the other's) and the memory of the
    // rows of lights
    struct FogCache
    {
        PerLightShadowCache::ShadowCacheType shadowCache;
        std::vector<FogRow, AlignedAllocator<FogRow>> rows;

        // Per 8 lights what they bring to a diffuse ray (FogLightLanes)
        std::vector<Float8, AlignedAllocator<Float8>> brought;

        // lights: a slot for each and one for the environment
        explicit FogCache(ASizeT lights);
    };
}
