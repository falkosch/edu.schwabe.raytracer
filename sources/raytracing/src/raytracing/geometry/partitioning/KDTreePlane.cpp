#include "raytracing/geometry/partitioning/KDTreePlane.h"
#include "../../../stdafx.h"

namespace raytracer
{
    KDTreePlane::KDTreePlane() noexcept : t(), splitAxis()
    {
    }

    KDTreePlane::KDTreePlane(const Float tIn, const ASizeT splitAxisIn) noexcept : t(tIn), splitAxis(splitAxisIn)
    {
    }

    const Float4 KDTreePlane::splitMax(const Float4& min, const Float4& max) const noexcept
    {
        const auto split = mix(min, max, t);
        return replaceComponent(max, split, splitAxis);
    }

    const Float4 KDTreePlane::splitMin(const Float4& min, const Float4& max) const noexcept
    {
        const auto split = mix(min, max, t);
        return replaceComponent(min, split, splitAxis);
    }

    const Float4 KDTreePlane::splitMax(const AxisAlignedBoundingBox& aabb) const noexcept
    {
        return splitMax(aabb.minimum, aabb.maximum);
    }

    const Float4 KDTreePlane::splitMin(const AxisAlignedBoundingBox& aabb) const noexcept
    {
        return splitMin(aabb.minimum, aabb.maximum);
    }
}