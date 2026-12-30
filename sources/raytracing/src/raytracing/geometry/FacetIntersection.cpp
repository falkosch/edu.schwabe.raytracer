#include "raytracing/geometry/FacetIntersection.h"
#include "../../stdafx.h"

namespace raytracer
{
    FacetIntersection::FacetIntersection() noexcept
        : textureFootprint(Zero<Float4>()), width(), node(), material(), coverage(One<Float>())
    {
    }
}