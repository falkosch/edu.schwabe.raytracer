#pragma once

#include "Color.h"

#include <vectorization.h>

namespace scenemodel
{
    using namespace vectorization;

    // A planet's rings (raytracer::sky::BodyRings), about its equator, by default Saturn's
    struct RingsModel
    {
        // Where they begin and end, in the planet's radii from its middle
        Float inner{static_cast<Float>(1.24)};
        Float outer{static_cast<Float>(2.27)};
        // What their ice and dust reflect
        Color color{Color::linearSRGB(static_cast<Float>(0.6), static_cast<Float>(0.52), static_cast<Float>(0.42))};
        // The share of the light straight through that the densest ring takes, within [0, 1]
        Float opacity{static_cast<Float>(0.9)};

        [[nodiscard]] bool operator==(const RingsModel& other) const noexcept = default;
    };
}
