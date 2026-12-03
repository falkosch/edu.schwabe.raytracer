#include "raytracing/geometry/forms/Octahedron.h"
#include "../../../stdafx.h"

namespace raytracer
{
    Octahedron::Octahedron()
        : SlabSolid({
              // the upper faces, each with the opposite one below
              {{0.f, 1.f, 0.f}, {0.f, 0.f, 1.f}, {1.f, 0.f, 0.f}},
              {{0.f, -1.f, 0.f}, {-1.f, 0.f, 0.f}, {0.f, 0.f, -1.f}},
              {{0.f, 1.f, 0.f}, {1.f, 0.f, 0.f}, {0.f, 0.f, -1.f}},
              {{0.f, -1.f, 0.f}, {0.f, 0.f, 1.f}, {-1.f, 0.f, 0.f}},
              {{0.f, 1.f, 0.f}, {0.f, 0.f, -1.f}, {-1.f, 0.f, 0.f}},
              {{0.f, -1.f, 0.f}, {1.f, 0.f, 0.f}, {0.f, 0.f, 1.f}},
              {{0.f, 1.f, 0.f}, {-1.f, 0.f, 0.f}, {0.f, 0.f, 1.f}},
              {{0.f, -1.f, 0.f}, {0.f, 0.f, -1.f}, {1.f, 0.f, 0.f}},
          })
    {
    }

    Octahedron::~Octahedron() = default;
}
