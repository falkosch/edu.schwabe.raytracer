#pragma once

#include "SlabSolid.h"

namespace raytracer
{
    // A regular hexagonal prism around the y axis from y = -1 to y = 1, its upright edges at the distance 1 from the
    // axis, two of them at +x and -x
    struct HexagonalPrism : SlabSolid
    {
        HexagonalPrism();

        ~HexagonalPrism() override;
    };
}
