#pragma once

#include "CameraModel.h"

#include <raytracing/shading/device/DeviceLook.h>
#include <vectorization.h>

#include <optional>

namespace scenemodel
{
    using namespace vectorization;

    // Whether the sensor is an image intensifier's
    [[nodiscard]] bool isIntensifier(raytracer::spectral::Sensor sensor) noexcept;

    // Whether it sits in a device that CameraModel::device describes: an image intensifier or a thermal camera
    [[nodiscard]] bool hasDevice(raytracer::spectral::Sensor sensor) noexcept;

    // The illuminance (lux of light of 2856 K, by which the tubes are measured) on an image intensifier's photocathode
    // where the image shows a signal of 1, behind a goggle's objective, in a scene that shows a white surface under
    // whiteIlluminance (lux) as white
    [[nodiscard]] Float photocathodeIlluminance(raytracer::spectral::Sensor sensor, Float whiteIlluminance);

    // What the camera's device adds to its sensor's image; none where the camera has none
    [[nodiscard]] std::optional<raytracer::DeviceLook> compileDevice(const CameraModel& camera, Float whiteIlluminance);
}
