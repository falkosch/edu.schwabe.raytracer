#pragma once

#include "AxisAlignedBoundingBox.h"
#include "RayCast.h"

#include <vector>

namespace primitives
{
    using namespace vectorization;

    // A solid of revolution around the y axis, as a lathe turns it: a profile, a polyline of points (radius, height),
    // turned around the axis. Where an end of the profile doesn't lie on the axis, a level segment closes it to the
    // axis; along the axis it closes without a surface. The solid is what the closed profile encloses, even-odd where
    // it crosses itself. Each segment's surface is a cone's side between its ends' heights (a cylinder's for equal
    // radii, a ring where it runs level), exact as the capped cone's. Not convex in general: a ray may enter and leave
    // it many times.
    struct [[nodiscard]] LatheGeometry
    {
        // The most points of a profile; those beyond are left out
        static constexpr ASizeT MaxPoints = 64;

        // A piece's inner side on the axis, an edge without a surface
        static constexpr auto NoSegment = static_cast<UInt_32>(0xFFFFFFFF);

        // A bound's surface: a segment's cone (the segment's index times two) with its normal away from the axis (the
        // solid inside the cone) or towards it (bit 0), or with this flag a height's plane (the index into the heights
        // times two) with its normal down (the solid above it) or up (bit 0)
        static constexpr auto PlaneFlag = static_cast<UInt_32>(0x80000000);

        // An edge of the closed profile: a segment's index where it has a surface, NoSegment on the axis. The segments
        // count in the edges' order.
        struct Edge
        {
            Float2 from;
            Float2 to;
            UInt_32 segment;
        };

        // The solid in horizontal bands between the heights of the profile's points and of where it crosses itself,
        // each band's part between two of the segments that cross it (from the axis outwards, by the even-odd rule) a
        // piece: inside the outer segment's cone and outside the inner one's, which may be the axis. The pieces 8 in
        // lanes: the heights of their bands, their cones' radii along y as m + k y (the offsets m and the slopes k),
        // and what their bounds are: the outer and inner segments (NoSegment for the axis), the bands' lower and upper
        // heights
        struct PieceBlock
        {
            Float8 lowHeights;
            Float8 highHeights;
            Float8 outerOffsets;
            Float8 outerSlopes;
            Float8 innerOffsets;
            Float8 innerSlopes;
            UInt_32 outer[Float8::SIZE];
            UInt_32 inner[Float8::SIZE];
            ASizeT low[Float8::SIZE];
            ASizeT high[Float8::SIZE];

            // the lanes that hold a piece, as bits
            unsigned lanes;
        };

        // The merged spans of a ray's line, nearest first
        struct Spans
        {
            struct Bound
            {
                Float distance;
                UInt_32 surface;
            };

            struct Span
            {
                Bound entry;
                Bound exit;
            };

            // Each span has two of the line's crossings with the segments' surfaces, a segment's cone two at most
            static constexpr ASizeT Capacity = 2 * (MaxPoints + 2);

            Span spans[Capacity];
            ASizeT count{};

            // From here on, spans may be missing: positive infinity where all fitted
            Float knownUntil{Infinity<Float>()};

            // Adds a span, merged with those it overlaps or touches within the tolerance
            void add(Span span, Float tolerance) noexcept;
        };

        // Where a ray meets it: the distance and the surface there. The distance is the ray's maxDistance where it
        // misses, as the shapes' tests have it.
        using Hit = Spans::Bound;

        // The closed profile's edges in its order, the level ones that close it to the axis and those along the axis
        // included
        std::vector<Edge> edges;

        // The bands' heights, ascending
        std::vector<Float> heights;

        std::vector<PieceBlock> blocks;
        AxisAlignedBoundingBox bounding;

        // The largest extent of its bounds
        Float extent;

        // Radii below 0 count as 0. A profile of fewer than two points or without area encloses nothing.
        explicit LatheGeometry(const std::vector<Float2>& profile);
    };

    AxisAlignedBoundingBox bounding(const LatheGeometry& lathe) noexcept;

    // The spans of the ray's line (its direction of any length) inside the solid, merged, touching ones too, whether
    // behind its start or ahead, without culling or reach: what its spans as a CSG operand follow from
    void crossings(const Ray& ray, const LatheGeometry& lathe, LatheGeometry::Spans& spansOut) noexcept;

    // Where a ray starts as far as its spans are concerned: at its own bound where it starts on the lathe (originId),
    // else 0
    [[nodiscard]] Float startOf(
        const RayCast& rayCast, const LatheGeometry& lathe, const LatheGeometry::Spans& spans,
        Size2::ValueType originId
    ) noexcept;

    // The nearest hit of the ray (its direction of any length) on the lathe: the first bound of its spans ahead whose
    // face isn't culled (an entry a front face, an exit a back face), beyond the one where a ray starts on it itself
    // (originId)
    [[nodiscard]] LatheGeometry::Hit
    nearestIntersection(const RayCast& rayCast, const LatheGeometry& lathe, Size2::ValueType originId) noexcept;

    // The signed distance of a point (its w ignored) from the surface, negative inside (even-odd, as the solid): exact,
    // in the half-plane of the point's radius and height from the closed profile's edges off the axis. Infinite for a
    // lathe without surface.
    [[nodiscard]] Float signedDistance(const LatheGeometry& lathe, const Float4& point) noexcept;
}
