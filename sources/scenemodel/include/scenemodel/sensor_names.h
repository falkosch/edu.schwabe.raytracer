#pragma once

#include "Named.h"

#include <raytracing/shading/spectral/Sensor.h>

#include <array>
#include <optional>
#include <string_view>

namespace scenemodel
{
    using raytracer::spectral::Sensor;

    // The sensors in their order
    inline constexpr std::array SensorNames{
        Named{Sensor::Observer, "observer"}, Named{Sensor::Silicon, "silicon"}, Named{Sensor::Infrared, "infrared"},
        Named{Sensor::ColorInfrared, "color-infrared"}, Named{Sensor::ColorInfraredFilm, "color-infrared-film"},
        Named{Sensor::MultialkaliIntensifier, "intensifier-2"},
        Named{Sensor::GalliumArsenideIntensifier, "intensifier-3"}, Named{Sensor::Ultraviolet, "ultraviolet"},
        Named{Sensor::Thermal, "thermal"},
    };

    // The sensor of a name, or none
    [[nodiscard]] std::optional<Sensor> sensorNamed(std::string_view name) noexcept;
}
