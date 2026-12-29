#pragma once

#include <vectorization.h>

namespace scenemodel
{
    using namespace vectorization;

    // The device around a camera's sensor, as its data sheet describes it: what its image shows besides the scene
    // (device_compilation.h). An image intensifier's and a thermal camera's; each takes its own values, the other
    // sensors none
    struct DeviceModel
    {
        // An image intensifier's signal per its noise in a spot of 0.2 mm under 108 microlux, as the tubes are
        // measured: how many of the photons it counts. Little light comes in flashes
        Float signalToNoise{static_cast<Float>(25)};

        // The finest lines that its screen shows, in pairs of a bright and a dark one per millimetre
        Float resolution{static_cast<Float>(64)};

        // The diameter in millimetres of the halo around a bright light: four times the gap behind its photocathode
        Float haloDiameter{static_cast<Float>(0.8)};

        // How long the image takes, in seconds: the eye sums up a dim light's flashes over about a tenth
        Float exposureTime{static_cast<Float>(0.1)};

        // Whether the image is the tube's round one
        bool roundWindow{true};

        // A thermal camera's pixels along the image's longer side
        Float pixels{static_cast<Float>(320)};

        // The temperature difference at 30 degrees Celsius that is as large as its noise, in thousandths of a degree
        Float noise{static_cast<Float>(50)};

        [[nodiscard]] bool operator==(const DeviceModel&) const noexcept = default;
    };
}
