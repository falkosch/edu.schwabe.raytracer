#include "raytracing/geometry/forms/TriangularPrism.h"
#include "../../../stdafx.h"

#include <numbers>

namespace raytracer
{
    namespace
    {
        // Half a side, sqrt(3) / 2
        constexpr auto S = static_cast<Float>(std::numbers::sqrt3 / 2.0);

        // The cosine of 60 degrees
        const auto H = Half<Float>();
    }

    TriangularPrism::TriangularPrism()
        : SlabSolid({
              // the top and the bottom
              {{0, 1, -1}, {-S, 1, H}, {S, 1, H}},
              {{0, -1, -1}, {S, -1, H}, {-S, -1, H}},
              // the sides, none of which has an opposite one
              {{-S, -1, H}, {S, -1, H}, {S, 1, H}, {-S, 1, H}},
              {},
              {{S, -1, H}, {0, -1, -1}, {0, 1, -1}, {S, 1, H}},
              {},
              {{0, -1, -1}, {-S, -1, H}, {-S, 1, H}, {0, 1, -1}},
              {},
          })
    {
    }

    TriangularPrism::~TriangularPrism() = default;
}
