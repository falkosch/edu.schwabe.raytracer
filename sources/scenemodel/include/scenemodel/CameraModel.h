#pragma once

#include "DeviceModel.h"
#include "LensModel.h"

#include <raytracing/shading/color/Palette.h>
#include <raytracing/shading/spectral/Sensor.h>
#include <vectorization.h>

#include <optional>

namespace scenemodel
{
    using namespace vectorization;

    // Where the scene is seen from: the camera's position, the point it looks at (the horizon level: the camera
    // doesn't roll) and its vertical field of view in degrees. Opening a scene, and resetting the camera, moves the
    // view there. The defaults are the start camera the scenes were composed for. And what sees it: the sensor in the
    // place of the human eye, how its image shows, and the lens before it
    struct CameraModel
    {
        Float3 position{Zero<Float>(), Zero<Float>(), static_cast<Float>(3.2)};
        Float3 lookAt{};
        Float fieldOfView{static_cast<Float>(45)};

        raytracer::spectral::Sensor sensor{raytracer::spectral::Sensor::Observer};

        // The colours that a sensor of one channel shows in; none: its device's (devicePalette)
        std::optional<raytracer::color::Palette> palette{};

        // Whether the image is brightened or dimmed until its brightest parts are white (the exposure then counts from
        // there)
        bool automaticGain{};

        // The temperatures (degrees Celsius) that a thermal camera shows in its palette's first and last colour: its
        // level and span. None: from the coldest to the warmest in the image
        std::optional<Float2> temperatureRange{};

        // The device around the sensor of an image intensifier or a thermal camera, whose noise, halos and resolution
        // the image shows; none: a perfect one
        std::optional<DeviceModel> device{};

        // The lens that it sees the scene through; none: a pinhole, everything sharp
        std::optional<LensModel> lens{};

        // Compares every member (Float3's == yields a mask per component, so it can't be defaulted)
        [[nodiscard]] bool operator==(const CameraModel& other) const noexcept;
    };
}
