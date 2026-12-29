#pragma once

#include "ChannelModel.h"

#include <vectorization.h>

#include <optional>

namespace scenemodel
{
    using namespace vectorization;

    // An object's temperature, which a thermal camera sees, in degrees Celsius
    struct TemperatureModel
    {
        // Held at it: by a heater, a body, melting ice. None: what the air, the light and the surroundings make of it
        // (HeatModel)
        std::optional<Float> celsius{};

        // Where given, the degrees above are those inside, and so many watts pass through to the surface per square
        // metre and kelvin, which settles between them and the air: 0.3 an insulated wall, 3 a double window, 20 a
        // ceramic cup, 100 thin metal
        std::optional<Float> conductance{};

        // A pattern over the surface (an image, noise; its red value), times the span in degrees, added to it: the
        // warm chest and the cold hands of a figure, a heated floor's pipes. None: even
        std::optional<ChannelModel> pattern{};
        Float span{static_cast<Float>(10)};

        [[nodiscard]] bool operator==(const TemperatureModel&) const = default;
    };
}
