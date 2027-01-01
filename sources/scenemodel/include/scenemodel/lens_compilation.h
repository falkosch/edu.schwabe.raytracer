#pragma once

#include "CameraModel.h"

#include <raytracing/ThinLens.h>
#include <vectorization.h>

namespace scenemodel
{
    using namespace vectorization;

    // The raytracer's lens of the camera's (RaytraceParameters::lens), in a scene of that many units per metre: its
    // focus at the model's distance or at the look-at point's. No lens (a pinhole) where the camera has none or looks
    // at its own position without a focus distance
    raytracer::ThinLens compileLens(const CameraModel& camera, Float unitsPerMeter) noexcept;

    // The focal length in millimetres of the camera's lens for an image of that width per its height (CameraModel's
    // field of view is the vertical one, the sensor's width the image's): 1 / f = 1 / sensor's distance + 1 / focus
    // distance. 0 without a lens
    [[nodiscard]] Float focalLength(const CameraModel& camera, Float unitsPerMeter, Float aspect) noexcept;
}
