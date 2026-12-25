#pragma once

#include "../SurfaceDifferentials.h"

#include <primitives.h>

namespace raytracer
{
    using namespace vectorization;
    using namespace primitives;

    // The texture coordinates of a point on a face of a form in the box, as the box's own (BoxTextureMapping::PerFace):
    // the point projected along the face's axis, upright as seen from outside, the top face with -z up and the bottom
    // face with +z up, both coordinates in [0, 1]. The faces: 0 towards +y, 1 -y, 2 +x, 3 -x, 4 +z, 5 -z.
    Float4 boxFaceCoordinates(const Float4& point, const AxisAlignedBoundingBox& bounding, ASizeT face) noexcept;

    // The face whose axis is nearest to the normal
    [[nodiscard]] ASizeT boxFaceOf(const Float4& normal) noexcept;

    // The gradients of boxFaceCoordinates on the face, with the surface's curvature
    [[nodiscard]] SurfaceDifferentials
    boxFaceDifferentials(const AxisAlignedBoundingBox& bounding, ASizeT face, Float curvature = Zero<Float>()) noexcept;
}
