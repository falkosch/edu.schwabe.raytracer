#pragma once

#include "Form.h"

#include <vector>

namespace raytracer
{
    using namespace vectorization;
    using namespace primitives;

    // A solid of revolution around the y axis, as a lathe turns it: a profile, a polyline of points (radius, height),
    // turned around the axis. Where an end of the profile doesn't lie on the axis, a level segment closes it to the
    // axis; along the axis it closes without a surface. The solid is what the closed profile encloses, even-odd where
    // it crosses itself. Each segment's surface is a cone's side between its ends' heights (a cylinder's for equal
    // radii, a ring where it runs level), exact as the capped cone's. Not convex in general: a ray may enter and leave
    // it many times. Its smoothed normals bend across the profile's points where it turns by less than the smoothing
    // angle (at a point on the axis towards the axis), its surface normals are the segments'. Its texture coordinates:
    // u around the axis as on a cylinder, v along the closed profile by its length, from its start on the axis (0) to
    // its end there (1).
    class Lathe : public Form
    {
    public:
        // The most points of a profile; those beyond are left out
        static constexpr ASizeT MaxPoints = 64;

        // A segment of the closed profile with a surface (not on the axis): its ends (radius, height), the unit normals
        // there, smoothed, and its own, outwards (radius, height), and where it begins along the profile, by its length
        struct Segment
        {
            Float2 from;
            Float2 to;
            Float2 fromNormal;
            Float2 toNormal;
            Float2 normal;
            Float start;
            Float length;
        };

        // Radii below 0 count as 0. A profile of fewer than two points or without area encloses nothing. The smoothing
        // angle is in radians.
        explicit Lathe(const std::vector<Float2>& profile, Float smoothingAngle = Zero<Float>());

        ~Lathe() override;

        // The segments of the closed profile in its order, the level ones that close it to the axis included
        [[nodiscard]] const std::vector<Segment>& getSegments() const noexcept;

        // The closed profile's length, along the segments
        [[nodiscard]] Float getProfileLength() const noexcept;

        AxisAlignedBoundingBox getBounding() const noexcept override;

        // Its segments
        [[nodiscard]] ASizeT getFaceCount() const noexcept override;

        [[nodiscard]] Float findNearestIntersection(
            const RayCast& rayCast, const FacetIntersection* originIntersection, FacetIntersection& intersectionOut
        ) const noexcept override;

        [[nodiscard]] Float findAnyIntersection(
            const RayCast& rayCast, const FacetIntersection* originIntersection, FacetIntersection& intersectionOut
        ) const noexcept override;

        [[nodiscard]] bool isSolid() const noexcept override;

        void findSpans(const RayCast& rayCast, SpanList& spansOut) const noexcept override;

        void spanIntersection(
            const RayCast& rayCast, const SpanBound& bound, FacetIntersection& intersectionOut
        ) const noexcept override;

        // Its pieces' test, 8 at a time, and the spans' merge
        [[nodiscard]] Float getIndividualIntersectionCosts() const noexcept override;

    private:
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

        // The merged spans of a ray's line, local to the tests
        struct Spans;

        std::vector<Segment> segments;
        std::vector<Float> heights;
        std::vector<PieceBlock> blocks;
        AxisAlignedBoundingBox bounding;
        Float profileLength;

        // The largest extent of its bounds
        Float extent;

        void computeSpans(const RayCast& rayCast, Spans& spansOut) const noexcept;

        // Where a ray starts as far as its spans are concerned: at its own bound where it starts on the lathe, else 0
        [[nodiscard]] Float startOf(const RayCast& rayCast, const Spans& spans) const noexcept;

        void surfaceAt(
            const RayCast& rayCast, Float distance, UInt_32 surface, FacetIntersection& intersectionOut
        ) const noexcept;
    };
}
