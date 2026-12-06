#pragma once

#include <vectorization.h>

namespace benchmarks
{
    using namespace vectorization;

    // The test models of Mostajabodaveh et al. 2017 ("CSG Ray Tracing Revisited"): a plate with n spheres on top, the
    // same spheres cut out of it, a box without a grid of n overlapping spheres, n from 10 to 10^5. Times the rays,
    // the build and the memory of a CSG layer (operands moved and scaled, and with matrices) against a balanced tree of
    // CSG nodes (up to 2^15 operands, as deep as nodes nest).
    void runCSGBenchmarks();
}
