#pragma once

#include "HeightGrid.h"
#include "LandscapeParameters.h"

namespace raytracer
{
    // The landscape's ground without its clearings: the relief (raiseRelief) as it rises while rivers wear it down
    // (RiverErosion). Without erosion and a steepest slope the relief itself. A coarser one has the same hills, its
    // valleys run elsewhere
    [[nodiscard]] HeightGrid generateGround(const LandscapeParameters& parameters);

    // The ground with its clearings: generateGround and levelClearings
    [[nodiscard]] HeightGrid generateLandscape(const LandscapeParameters& parameters);
}
