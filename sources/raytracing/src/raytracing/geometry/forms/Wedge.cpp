#include "raytracing/geometry/forms/Wedge.h"
#include "../../../stdafx.h"

namespace raytracer
{
    Wedge::Wedge()
        : SlabSolid({
              // the triangles towards +z and -z
              {{-1, -1, 1}, {1, -1, 1}, {-1, 1, 1}},
              {{-1, -1, -1}, {-1, 1, -1}, {1, -1, -1}},
              // the bottom, the side towards -x and the slope
              {{-1, -1, -1}, {1, -1, -1}, {1, -1, 1}, {-1, -1, 1}},
              {},
              {{-1, -1, -1}, {-1, -1, 1}, {-1, 1, 1}, {-1, 1, -1}},
              {},
              {{1, -1, 1}, {1, -1, -1}, {-1, 1, -1}, {-1, 1, 1}},
              {},
          })
    {
    }

    Wedge::~Wedge() = default;
}
