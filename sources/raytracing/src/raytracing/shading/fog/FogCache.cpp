#include "raytracing/shading/fog/FogCache.h"
#include "../../../stdafx.h"

namespace raytracer
{
    FogCache::FogCache(const ASizeT lights)
        : shadowCache(lights)
    {
    }
}
