#pragma once

#include "raytracing/shading/spectral/SensorResponse.h"

#include <vectorization.h>

#include <memory>

namespace raytracer
{
    using namespace vectorization;

    // What light warms a surface by: a sensor that sees all of its power alike from 350 to 1100 nm, the range of the
    // lights' and the materials' spectra. A light of luminance 1 has that of a white surface under so many lux
    // (HeatSurroundings::illuminance). What it radiates beyond, in the infrared, is LightInfo::infrared's
    [[nodiscard]] std::shared_ptr<const spectral::SensorResponse> radiometer() noexcept;

    // The watts per square metre that a light has within the radiometer's range per lux, where its spectrum is 1 on the
    // mean over it (a flat spectrum of 1 has the luminance 1)
    [[nodiscard]] Float wattsPerLux() noexcept;
}
