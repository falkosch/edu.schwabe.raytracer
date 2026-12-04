#include "raytracing/shading/PerLightShadowCache.h"
#include "../../stdafx.h"

namespace raytracer
{
    PerLightShadowCache::PerLightShadowCache() noexcept : lastShadowedByFacet(), lastShadowedByObject()
    {
    }

    PerLightShadowCache::PerLightShadowCache(
        const Intersectable<RayCast, FacetIntersection>& lastShadowedByFacetIn,
        const ObjectGeometry& lastShadowedByObjectIn
    ) noexcept
        : lastShadowedByFacet(&lastShadowedByFacetIn), lastShadowedByObject(&lastShadowedByObjectIn)
    {
    }
}