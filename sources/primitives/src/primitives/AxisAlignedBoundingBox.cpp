#include "primitives/AxisAlignedBoundingBox.h"

#include <limits>

using namespace vectorization;

namespace primitives
{
    AxisAlignedBoundingBox::AxisAlignedBoundingBox() noexcept
        : minimum(std::numeric_limits<Float4::ValueType>::max()),
          maximum(std::numeric_limits<Float4::ValueType>::lowest())
    {
    }

    AxisAlignedBoundingBox::AxisAlignedBoundingBox(const Float4& a, const Float4& b) noexcept
        : minimum(min(a, b)), maximum(max(a, b))
    {
    }

    Float4 extents(const AxisAlignedBoundingBox& box) noexcept
    {
        return box.maximum - box.minimum;
    }

    Float4 halfLengths(const AxisAlignedBoundingBox& box) noexcept
    {
        return extents(box) * Half<Float4>();
    }

    Float4 center(const AxisAlignedBoundingBox& box) noexcept
    {
        return center(box, halfLengths(box));
    }

    Float4 center(const AxisAlignedBoundingBox& box, const Float4& halfLengths) noexcept
    {
        return halfLengths + box.minimum;
    }

    Float surfaceArea(const AxisAlignedBoundingBox& box) noexcept
    {
        return surfaceArea(box, extents(box));
    }

    Float surfaceArea(const AxisAlignedBoundingBox& /* box */, const Float4& extents) noexcept
    {
        const auto t = zzyy(extents) * yxxy(extents);
        return horizontalSum3(t + t);
    }

    AxisAlignedBoundingBox extendBy(const AxisAlignedBoundingBox& box, const Float4& by) noexcept
    {
        AxisAlignedBoundingBox r;
        r.minimum = min(by, box.minimum);
        r.maximum = max(by, box.maximum);
        return r;
    }

    AxisAlignedBoundingBox
    extendBy(const AxisAlignedBoundingBox& box, const Float4& byMin, const Float4& byMax) noexcept
    {
        AxisAlignedBoundingBox r;
        r.minimum = min(box.minimum, byMin);
        r.maximum = max(box.maximum, byMax);
        return r;
    }

    AxisAlignedBoundingBox extendBy(const AxisAlignedBoundingBox& box, const AxisAlignedBoundingBox& by) noexcept
    {
        return extendBy(box, by.minimum, by.maximum);
    }

    AxisAlignedBoundingBox clamp(const AxisAlignedBoundingBox& box, const AxisAlignedBoundingBox& by) noexcept
    {
        AxisAlignedBoundingBox r;
        r.minimum = clamp(box.minimum, by.minimum, by.maximum);
        r.maximum = clamp(box.maximum, by.minimum, by.maximum);
        return r;
    }

    namespace
    {
        template <ASizeT RowIndex>
        struct TransformationHelper
        {
            static void
            apply(AxisAlignedBoundingBox& out, const AxisAlignedBoundingBox& toTransform, const MFloat4x4& m) noexcept
            {
                const auto f = row<RowIndex>(m);
                const auto a = f * toTransform.minimum, b = f * toTransform.maximum;
                const auto minDistanceSum = horizontalSum3v(min(a, b));
                const auto maxDistanceSum = horizontalSum3v(max(a, b));
                out.minimum =
                    replaceComponent<RowIndex>(out.minimum, component<RowIndex>(out.minimum + minDistanceSum));
                out.maximum =
                    replaceComponent<RowIndex>(out.maximum, component<RowIndex>(out.maximum + maxDistanceSum));
            }
        };
    }

    AxisAlignedBoundingBox transform(const AxisAlignedBoundingBox& box, const MFloat4x4& by) noexcept
    {
        // Take care of translation first
        const auto t = yw_yw(
            zw_zw(row<VectorIndices::X>(by), row<VectorIndices::Y>(by)), zw_zw(row<VectorIndices::Z>(by), One<Float4>())
        );

        AxisAlignedBoundingBox boxOut;
        boxOut.minimum = t;
        boxOut.maximum = t;
        // Now find the extreme points by considering the product of the
        // min and max with each row of by.
        TransformationHelper<VectorIndices::X>::apply(boxOut, box, by);
        TransformationHelper<VectorIndices::Y>::apply(boxOut, box, by);
        TransformationHelper<VectorIndices::Z>::apply(boxOut, box, by);
        return boxOut;
    }

    bool overlaps(const AxisAlignedBoundingBox& box, const Float4& by) noexcept
    {
        const auto minimumIsBefore = box.minimum >= by;
        const auto maximumIsAfter = box.maximum <= by;
        return allTrue3(minimumIsBefore & maximumIsAfter);
    }

    bool overlaps(const AxisAlignedBoundingBox& a, const AxisAlignedBoundingBox& b) noexcept
    {
        const auto minimumAIsBeforeMaximumB = a.minimum > b.maximum;
        const auto minimumBIsBeforeMaximumA = b.minimum > a.maximum;
        return allFalse3(minimumAIsBeforeMaximumB | minimumBIsBeforeMaximumA);
    }

    namespace
    {
        // The distances per axis where the ray crosses the plane by which it enters the box's slab, and the one by
        // which it leaves it, told by the direction's sign. Along a slab (a direction of 0) they are infinite, with the
        // sign that tells whether the ray runs inside of it; in one of its planes, 0 * infinity is a NaN, which max and
        // min replace by their second operand: the plane belongs to the box, the slab doesn't limit the ray.
        inline Float4 slabEntries(const Ray& ray, const AxisAlignedBoundingBox& box) noexcept
        {
            const auto planes = blendMasked(box.minimum, box.maximum, ray.reciprocalDirection);
            return max((planes - ray.origin) * ray.reciprocalDirection, NegativeInfinity<Float4>());
        }

        inline Float4 slabExits(const Ray& ray, const AxisAlignedBoundingBox& box) noexcept
        {
            const auto planes = blendMasked(box.maximum, box.minimum, ray.reciprocalDirection);
            return min((planes - ray.origin) * ray.reciprocalDirection, Infinity<Float4>());
        }

        /**
         * @see Based on: "A Cross-Platform Framework for Interactive Ray Tracing", Geimer and Müller.
         * @param ray ray
         * @param a first box to test
         * @param b second box to test
         * @return .x: near distance to "a", .y: far distance to "a", .z: near distance to "b", .w: far distance to "b"
         */
        inline Float4 computeBoxIntersectionCoefficients(
            const Ray& ray, const AxisAlignedBoundingBox& a, const AxisAlignedBoundingBox& b
        ) noexcept
        {
            auto vMinA = slabEntries(ray, a);
            auto vMaxA = slabExits(ray, a);
            auto vMinB = slabEntries(ray, b);
            auto vMaxB = slabExits(ray, b);

            auto hA = xy_xy(vMinA, vMaxA);
            auto hB = xy_xy(vMinB, vMaxB);
            auto hX = xz_xz(hA, hB);
            auto hY = yw_yw(hA, hB);
            auto hZ = xz_xz(zw_zw(vMinA, vMaxA), zw_zw(vMinB, vMaxB));

            return blend<false, true, false, true>(max(hZ, max(hX, hY)), min(hZ, min(hX, hY)));
        }
    }

    Float4::VectorBoolType
    overlaps(const RayCast& rayCast, const AxisAlignedBoundingBox& a, const AxisAlignedBoundingBox& b) noexcept
    {
        auto entryDistances = Float4();
        return overlaps(rayCast, a, b, entryDistances);
    }

    Float4::VectorBoolType overlaps(
        const RayCast& rayCast, const AxisAlignedBoundingBox& a, const AxisAlignedBoundingBox& b,
        Float4& entryDistancesOut
    ) noexcept
    {
        const auto distances = computeBoxIntersectionCoefficients(rayCast.ray, a, b);
        const auto farDistances = yyww(distances);
        const auto nearDistances = xxzz(distances);
        entryDistancesOut = nearDistances;
        // overlaps if
        // 1. (c.y >= c.x, c.w >= c.z) and
        // 2. (c.y >= 0, c.w >= 0) and
        // 3. (c.x < 0, c.z < 0) or ray is in front and reaches the boxes
        // optimized with c & (a | !b) == !(!a & b) & c using andnot(x, y) = !x & y
        const auto validDistances = farDistances >= nearDistances;
        const auto positiveFarDistances = farDistances >= Zero<Float4>();
        const auto negativeNearDistances = nearDistances < Zero<Float4>();
        return validDistances
            & andnot(andnot(negativeNearDistances, outOfReach(rayCast, nearDistances)), positiveFarDistances);
    }

    namespace
    {
        // The near distance t0 is set to "t.x". The far distance t1 is set "t.y" while "t.z" and "t.w" will be set to
        // zero.
        inline Float4 computeBoxIntersectionCoefficients(const Ray& ray, const AxisAlignedBoundingBox& box) noexcept
        {
            // based on: "A Cross-Platform Framework for Interactive Ray Tracing", Geimer and Müller.
            const auto vMin = slabEntries(ray, box);
            const auto vMax = slabExits(ray, box);
            const auto vXYx2 = xy_xy(vMin, vMax);
            const auto vXZx2 = xz_xz(vMin, vMax);
            const auto hMinXXYZx2 = min(vXYx2, vXZx2);
            const auto hMaxXXYZx2 = max(vXYx2, vXZx2);
            // x = t0, y = t1, z = w = 0
            return xz_xz(xy_zw(max(hMaxXXYZx2, yyww(hMaxXXYZx2)), min(hMinXXYZx2, yyww(hMinXXYZx2))), Zero<Float4>());
        }

        /**
         * Compares box intersection near distance and far distance
         * @param c .x: near distance, .y: far distance, .z: 0
         * @return .x: c.x \< c.x = always false, .y: c.y \< c.x, .z: c.x \< c.z, .w: c.y \< c.z
         */
        inline Float4::VectorBoolType testBoxIntersectionCoefficients(const Float4& c) noexcept
        {
            return xyxy(c) < xxzz(c);
        }
    }

    bool overlaps(const RayCast& rayCast, const AxisAlignedBoundingBox& box) noexcept
    {
        const auto c = computeBoxIntersectionCoefficients(rayCast.ray, box);
        const auto check = testBoxIntersectionCoefficients(c);

        // no hit when t.y < t.x or t.y < 0
        if (y(check | wwww(check)))
        {
            return false;
        }

        // if check.z is true, then ray overlaps the box; otherwise ray is in front and may not reach it
        // optimized with (box | !b) == !(!box & b) using andnot(x, y) = !x & y
        return !x(andnot(zzww(check), outOfReach(rayCast, c)));
    }

    bool overlapsWithin(const RayCast& rayCast, const AxisAlignedBoundingBox& box, const Float reach) noexcept
    {
        const auto c = computeBoxIntersectionCoefficients(rayCast.ray, box);

        // no hit when t.y < t.x or t.y < 0
        if (const auto check = testBoxIntersectionCoefficients(c); y(check | wwww(check)))
        {
            return false;
        }

        // the ray starts inside (t.x < 0) or enters the box within the reach
        return !(x(c) >= reach);
    }

    Float nearestIntersection(
        const RayCast& rayCast, const AxisAlignedBoundingBox& box, const Size2::ValueType originId
    ) noexcept
    {
        const auto c = computeBoxIntersectionCoefficients(rayCast.ray, box);
        const auto check = testBoxIntersectionCoefficients(c);

        // no hit when c.y < c.x or c.y < 0
        if (y(check | wwww(check)))
        {
            return rayCast.maxDistance;
        }

        // A ray that starts on the box starts at c.x or behind it, and at c.y where it leaves the box: where the middle
        // between both isn't ahead.
        const auto selfOccluded = convert<Float4::VectorBoolType>(selfOcclusion(rayCast, originId));
        const auto leaving = c + yxwz(c) <= Zero<Float4>();

        // reject c.y if backface culled or selfOccluded
        const auto tt =
            blendMasked(yyww(c), Float4(rayCast.maxDistance), (selfOccluded & leaving) | backfaceCulledv(rayCast));

        // reject c.x if c.x < 0 or selfOccluded or frontfaceCulled
        return x(blendMasked(c, tt, zwzw(check) | selfOccluded | frontfaceCulledv(rayCast)));
    }

    Float4 crossings(const Ray& ray, const AxisAlignedBoundingBox& box) noexcept
    {
        return computeBoxIntersectionCoefficients(ray, box);
    }

    Float signedDistance(const AxisAlignedBoundingBox& box, const Float4& point) noexcept
    {
        // how far beyond the faces along each axis: outside the length of what is beyond, inside the least depth
        const auto half = halfLengths(box);
        const auto beyond = abs(point - center(box, half)) - half;
        return x(length3v(max(beyond, Zero<Float4>())) + min(max3v(beyond), Zero<Float4>()));
    }
}
