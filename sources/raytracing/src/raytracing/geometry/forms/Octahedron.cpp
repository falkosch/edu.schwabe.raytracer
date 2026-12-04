#include "raytracing/geometry/forms/Octahedron.h"
#include "../../../stdafx.h"

namespace raytracer
{
    Octahedron::Octahedron()
        : SlabSolid({
              // the upper faces, each with the opposite one below
              {{0, 1, 0}, {0, 0, 1}, {1, 0, 0}},
              {{0, -1, 0}, {-1, 0, 0}, {0, 0, -1}},
              {{0, 1, 0}, {1, 0, 0}, {0, 0, -1}},
              {{0, -1, 0}, {0, 0, 1}, {-1, 0, 0}},
              {{0, 1, 0}, {0, 0, -1}, {-1, 0, 0}},
              {{0, -1, 0}, {1, 0, 0}, {0, 0, 1}},
              {{0, 1, 0}, {-1, 0, 0}, {0, 0, 1}},
              {{0, -1, 0}, {0, 0, -1}, {1, 0, 0}},
          })
    {
    }

    Octahedron::~Octahedron() = default;
}
