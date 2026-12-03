#include "raytracing/geometry/forms/HexagonalPrism.h"
#include "../../../stdafx.h"

namespace raytracer
{
    namespace
    {
        // The distance of a side from the axis, sqrt(3) / 2
        constexpr Float S = 0.8660254f;
    }

    HexagonalPrism::HexagonalPrism()
        : SlabSolid({
              // the top and the bottom
              {{1.f, 1.f, 0.f}, {.5f, 1.f, -S}, {-.5f, 1.f, -S}, {-1.f, 1.f, 0.f}, {-.5f, 1.f, S}, {.5f, 1.f, S}},
              {{1.f, -1.f, 0.f}, {.5f, -1.f, S}, {-.5f, -1.f, S}, {-1.f, -1.f, 0.f}, {-.5f, -1.f, -S}, {.5f, -1.f, -S}},
              // the sides, each with the opposite one
              {{-.5f, -1.f, S}, {.5f, -1.f, S}, {.5f, 1.f, S}, {-.5f, 1.f, S}},
              {{.5f, -1.f, -S}, {-.5f, -1.f, -S}, {-.5f, 1.f, -S}, {.5f, 1.f, -S}},
              {{.5f, -1.f, S}, {1.f, -1.f, 0.f}, {1.f, 1.f, 0.f}, {.5f, 1.f, S}},
              {{-.5f, -1.f, -S}, {-1.f, -1.f, 0.f}, {-1.f, 1.f, 0.f}, {-.5f, 1.f, -S}},
              {{1.f, -1.f, 0.f}, {.5f, -1.f, -S}, {.5f, 1.f, -S}, {1.f, 1.f, 0.f}},
              {{-1.f, -1.f, 0.f}, {-.5f, -1.f, S}, {-.5f, 1.f, S}, {-1.f, 1.f, 0.f}},
          })
    {
    }

    HexagonalPrism::~HexagonalPrism() = default;
}
