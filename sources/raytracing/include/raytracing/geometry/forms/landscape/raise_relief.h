#pragma once

#include "HeightGrid.h"
#include "LandscapeParameters.h"

namespace raytracer
{
    // The landscape's ground as it would rise without rivers, at the points of a grid of as many cells along its longer
    // side: fractal noise, of ridges as far as it says, its coordinates pushed about by another noise (warped), sunk to
    // 0 towards the edges. 0 or more. Features smaller than the grid's cells are left out, not sampled at random, so a
    // coarser grid has the same hills
    [[nodiscard]] HeightGrid raiseRelief(const LandscapeParameters& parameters, UInt_32 cells);
}
