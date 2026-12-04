#pragma once

#include "CameraModel.h"

#include <vectorization.h>

namespace scenemodel
{
    using namespace vectorization;

    // The view matrix of the raytracer's camera (raytracer::Camera::setViewMatrix) that sees the scene as the model
    // says: from its position towards its look-at point, level with the horizon (+y up). A look-at point at the
    // position looks along -z, one straight above or below keeps -z as the image's up.
    MFloat4x4 compileCamera(const CameraModel& camera) noexcept;

    // The camera model of a view matrix (without scale): its position, the point at the distance along its view
    // direction and the field of view. Its roll, which the model hasn't, is lost.
    [[nodiscard]] CameraModel cameraOfView(const MFloat4x4& view, Float fieldOfView, Float lookAtDistance) noexcept;

    // The distance from the camera's position to its look-at point
    [[nodiscard]] Float lookAtDistance(const CameraModel& camera) noexcept;
}
