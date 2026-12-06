#pragma once

#include "TransformInfo.h"

namespace raytracer
{
    using namespace vectorization;

    // The model matrix of a transform: the scale, then the rotations about x, y and z, then the translation (an
    // object's, ObjectGeometry, and a CSG operand's)
    [[nodiscard]] MFloat4x4 transformMatrix(const TransformInfo& transform) noexcept;
}
