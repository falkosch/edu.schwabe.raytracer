#pragma once

#include <vectorization.h>

namespace scenemodel
{
    using namespace vectorization;

    // The rotation of the angles in degrees about x, y and z, in the order ObjectGeometry applies an object's (x
    // first); its columns are the turned axes
    MFloat4x4 orientationOf(const Float3& rotation) noexcept;
}
