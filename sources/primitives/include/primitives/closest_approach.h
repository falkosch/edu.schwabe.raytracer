#pragma once

#include "RayCast.h"

namespace primitives
{
    using namespace vectorization;

    // The distance along the ray (its direction of any length) at which it comes nearest to the origin, broadcast. The
    // tests of the curved forms start from there instead of from the ray's origin: their polynomials in the distance
    // keep their precision however far away the ray begins.
    Float4 closestApproach(const Ray& ray) noexcept;
}
