#include "raytracing/geometry/forms/HexagonalPrism.h"
#include "../../../stdafx.h"

#include <numbers>

namespace raytracer
{
    namespace
    {
        // The distance of a side from the axis, sqrt(3) / 2
        constexpr auto S = static_cast<Float>(std::numbers::sqrt3 / 2.0);

        // The cosine of 60 degrees
        const auto H = Half<Float>();
    }

    HexagonalPrism::HexagonalPrism()
        : SlabSolid({
              // the top and the bottom
              {{1, 1, 0}, {H, 1, -S}, {-H, 1, -S}, {-1, 1, 0}, {-H, 1, S}, {H, 1, S}},
              {{1, -1, 0}, {H, -1, S}, {-H, -1, S}, {-1, -1, 0}, {-H, -1, -S}, {H, -1, -S}},
              // the sides, each with the opposite one
              {{-H, -1, S}, {H, -1, S}, {H, 1, S}, {-H, 1, S}},
              {{H, -1, -S}, {-H, -1, -S}, {-H, 1, -S}, {H, 1, -S}},
              {{H, -1, S}, {1, -1, 0}, {1, 1, 0}, {H, 1, S}},
              {{-H, -1, -S}, {-1, -1, 0}, {-1, 1, 0}, {-H, 1, -S}},
              {{1, -1, 0}, {H, -1, -S}, {H, 1, -S}, {1, 1, 0}},
              {{-1, -1, 0}, {-H, -1, S}, {-H, 1, S}, {-1, 1, 0}},
          })
    {
    }

    HexagonalPrism::~HexagonalPrism() = default;
}
