#pragma once

#include "GoboPlane.h"

#include <vectorization.h>

#include <string>

namespace scenemodel
{
    using namespace vectorization;

    // A spot light's gobo: a transmission texture (the image data/gobos/<texture>.ppm, whose colours colour the light)
    // in the gate or the shutter's plane, spanning the bounding square of that plane's outline, turned by the rotation
    // in degrees
    struct SpotGoboModel
    {
        std::string texture;
        GoboPlane plane{GoboPlane::Gate};
        Float rotation{};

        [[nodiscard]] bool operator==(const SpotGoboModel& other) const = default;
    };
}
