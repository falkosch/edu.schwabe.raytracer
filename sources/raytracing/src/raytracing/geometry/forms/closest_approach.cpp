#include "raytracing/geometry/forms/closest_approach.h"
#include "../../../stdafx.h"

namespace raytracer
{
    Float4 closestApproach(const Ray& ray) noexcept
    {
        return dot3v(ray.origin, ray.direction) / -dot3v(ray.direction, ray.direction);
    }
}
