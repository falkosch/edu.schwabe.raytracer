#include "raytracing/geometry/SceneIntersection.h"
#include "../../stdafx.h"

namespace raytracer
{
    SceneIntersection::SceneIntersection() noexcept
        : object()
    {
    }

    void SceneIntersection::reflectAlong(const Float4& direction) noexcept
    {
        const Float4 NdotI = dotv(smoothedNormal, direction);
        smoothedNdotI = NdotI;
        reflectedDirection = reflect(direction, smoothedNormal, NdotI);
    }
}