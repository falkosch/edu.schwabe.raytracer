#pragma once

#include "Vector3.h"

namespace scenemodel
{
    using namespace vectorization;

    // Where the scene is seen from: the camera's position, the point it looks at (the horizon level: the camera
    // doesn't roll) and its vertical field of view in degrees. Opening a scene, and resetting the camera, moves the
    // view there. The defaults are the start camera the scenes were composed for.
    struct CameraModel
    {
        Vector3 position{0.f, 0.f, 3.2f};
        Vector3 lookAt{};
        Float fieldOfView{45.f};

        bool operator==(const CameraModel&) const = default;
    };
}
