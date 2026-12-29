#pragma once

#include "BackgroundModel.h"
#include "StarsModel.h"

namespace scenemodel
{
    using namespace vectorization;

    // How the stars stand over the sky's place at its time: the axes of the star field's frame (its galaxy's middle
    // along +x, the galaxy's pole along +y: raytracer::sky::StarField) in the scene, the matrix's columns. The
    // celestial pole stands as high as the latitude, towards north, and the stars turn about it by the sidereal time
    [[nodiscard]] MFloat4x4 starOrientation(const BackgroundModel& background, const StarsModel& stars) noexcept;
}
