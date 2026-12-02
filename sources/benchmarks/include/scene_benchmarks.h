#pragma once

#include <vectorization.h>

namespace benchmarks
{
    using namespace vectorization;

    // Moves objects of a scene like the Procedural one (8000 spheres and boxes in a grid) and times the scene graph's
    // updates against full builds, and the rays in the updated graph against a new one's.
    void runSceneBenchmarks(ASizeT repetitions);
}
