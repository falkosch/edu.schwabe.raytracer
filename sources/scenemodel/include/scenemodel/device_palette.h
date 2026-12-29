#pragma once

#include <raytracing/shading/color/Palette.h>
#include <raytracing/shading/spectral/Sensor.h>

namespace scenemodel
{
    // What the device of a sensor of one channel shows its image in: an intensifier's phosphor, greys for a camera's
    [[nodiscard]] raytracer::color::Palette devicePalette(raytracer::spectral::Sensor sensor) noexcept;
}
