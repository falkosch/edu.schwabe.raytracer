#include "raytracing/geometry/partitioning/KDTreeWideNode.h"
#include "../../../stdafx.h"

namespace raytracer
{
    unsigned overlappedLanes(const RayCast& rayCast, const KDTreeWideRay& ray, const KDTreeWideNode& node) noexcept
    {
        auto entryDistances = KDTreeWideLanes();
        return overlappedLanes(rayCast, ray, node, entryDistances);
    }

    unsigned overlappedLanes(
        const RayCast& rayCast, const KDTreeWideRay& ray, const KDTreeWideNode& node, KDTreeWideLanes& entryDistancesOut
    ) noexcept
    {
        // computeBoxIntersectionCoefficients in AxisAlignedBoundingBox.cpp, lane-wise
        const auto& planes = node.planes;
        const auto nearX = (planes[ray.entryX] - ray.originX) * ray.reciprocalX;
        const auto farX = (planes[ray.entryX ^ One<ASizeT>()] - ray.originX) * ray.reciprocalX;
        const auto nearY = (planes[ray.entryY] - ray.originY) * ray.reciprocalY;
        const auto farY = (planes[ray.entryY ^ One<ASizeT>()] - ray.originY) * ray.reciprocalY;
        const auto nearZ = (planes[ray.entryZ] - ray.originZ) * ray.reciprocalZ;
        const auto farZ = (planes[ray.entryZ ^ One<ASizeT>()] - ray.originZ) * ray.reciprocalZ;
        // a NaN where the ray runs in a plane: max and min take their second operand instead, the slab doesn't limit it
        const auto nearDistances = max(nearZ, max(nearY, max(nearX, NegativeInfinity<KDTreeWideLanes>())));
        const auto farDistances = min(farZ, min(farY, min(farX, Infinity<KDTreeWideLanes>())));
        entryDistancesOut = nearDistances;

        // overlaps(rayCast, a, b)
        const auto validDistances = farDistances >= nearDistances;
        const auto positiveFarDistances = farDistances >= Zero<KDTreeWideLanes>();
        const auto negativeNearDistances = nearDistances < Zero<KDTreeWideLanes>();
        const auto overlapping = validDistances &
            andnot(andnot(negativeNearDistances, outOfReach(rayCast, nearDistances)), positiveFarDistances);
        return static_cast<unsigned>(isNegative(overlapping)) & node.lanes;
    }
}
