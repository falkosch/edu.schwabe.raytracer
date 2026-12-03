#pragma once

#include "SlabSolid.h"

namespace raytracer
{
    // A regular triangular prism around the y axis from y = -1 to y = 1, its upright edges at the distance 1 from the
    // axis, one of them at -z
    struct TriangularPrism : SlabSolid
    {
        TriangularPrism();

        ~TriangularPrism() override;
    };
}
