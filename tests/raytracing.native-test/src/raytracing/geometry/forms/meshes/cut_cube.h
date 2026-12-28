#pragma once

#include "raytracing_tests.h"

#include <raytracing/geometry/forms/meshes/Mesh.h>

#include <memory>

namespace raytracer::test
{
    // A closed cube mesh from -0.5 to 0.5 whose faces across the z axis are cut out where x is below 0 (a mask of two
    // texels, u = x + 0.5), its other four faces whole; with a KD-tree over its facets or without
    [[nodiscard]] std::shared_ptr<Mesh> cutCube(bool withTree);
}
