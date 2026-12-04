#pragma once

#include <vectorization.h>

namespace scenemodel
{
    using namespace vectorization;

    // Where the scene is seen from: the camera's position, the point it looks at (the horizon level: the camera
    // doesn't roll) and its vertical field of view in degrees. Opening a scene, and resetting the camera, moves the
    // view there. The defaults are the start camera the scenes were composed for.
    struct CameraModel
    {
        Float3 position{Zero<Float>(), Zero<Float>(), static_cast<Float>(3.2)};
        Float3 lookAt{};
        Float fieldOfView{static_cast<Float>(45)};

        // Compares every member (Float3's == yields a mask per component, so it can't be defaulted)
        [[nodiscard]] bool operator==(const CameraModel& other) const noexcept;
    };
}
