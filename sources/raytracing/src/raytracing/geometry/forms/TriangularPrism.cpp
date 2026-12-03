#include "raytracing/geometry/forms/TriangularPrism.h"
#include "../../../stdafx.h"

namespace raytracer
{
    namespace
    {
        // Half a side, sqrt(3) / 2
        constexpr Float S = 0.8660254f;
    }

    TriangularPrism::TriangularPrism()
        : SlabSolid({
              // the top and the bottom
              {{0.f, 1.f, -1.f}, {-S, 1.f, .5f}, {S, 1.f, .5f}},
              {{0.f, -1.f, -1.f}, {S, -1.f, .5f}, {-S, -1.f, .5f}},
              // the sides, none of which has an opposite one
              {{-S, -1.f, .5f}, {S, -1.f, .5f}, {S, 1.f, .5f}, {-S, 1.f, .5f}},
              {},
              {{S, -1.f, .5f}, {0.f, -1.f, -1.f}, {0.f, 1.f, -1.f}, {S, 1.f, .5f}},
              {},
              {{0.f, -1.f, -1.f}, {-S, -1.f, .5f}, {-S, 1.f, .5f}, {0.f, 1.f, -1.f}},
              {},
          })
    {
    }

    TriangularPrism::~TriangularPrism() = default;
}
