#include "raytracing/geometry/forms/box_face_coordinates.h"
#include "../../../stdafx.h"

namespace raytracer
{
    namespace
    {
        constexpr ASizeT FaceCount = 6;

        // u and v as planes over the relative position (w 1)
        const Float4 UPlanes[FaceCount] = {
            OneX<Float4>(), OneX<Float4>(), OneW<Float4>() - OneZ<Float4>(), OneZ<Float4>(), OneX<Float4>(),
            OneW<Float4>() - OneX<Float4>()
        };
        const Float4 VPlanes[FaceCount] = {
            OneW<Float4>() - OneZ<Float4>(), OneZ<Float4>(), OneY<Float4>(), OneY<Float4>(), OneY<Float4>(),
            OneY<Float4>()
        };
    }

    Float4
    boxFaceCoordinates(const Float4& point, const AxisAlignedBoundingBox& bounding, const ASizeT face) noexcept
    {
        const auto relative = clamp(
            (point - bounding.minimum) / max(extents(bounding), Epsilon<Float4>()), Zero<Float4>(), One<Float4>()
        );
        return mapOrthogonal(oneW(relative), UPlanes[face], VPlanes[face]);
    }

    ASizeT boxFaceOf(const Float4& normal) noexcept
    {
        // per axis (x, y, z) its positive face, the negative one after it
        constexpr ASizeT faces[] = {2, 0, 4};
        const auto axis = argmax3(abs(normal));
        return faces[axis] + static_cast<ASizeT>(isNegative(normal) >> axis & 1);
    }

    SurfaceDifferentials boxFaceDifferentials(
        const AxisAlignedBoundingBox& bounding, const ASizeT face, const Float curvature
    ) noexcept
    {
        const auto perExtents = zeroW(One<Float4>() / max(extents(bounding), Epsilon<Float4>()));
        return {UPlanes[face] * perExtents, VPlanes[face] * perExtents, curvature};
    }
}
