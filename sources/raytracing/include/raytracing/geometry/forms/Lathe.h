#pragma once

#include "Form.h"

#include <vector>

namespace raytracer
{
    using namespace vectorization;
    using namespace primitives;

    // A solid of revolution around the y axis, as a lathe turns it: a profile, a polyline of points (radius, height),
    // turned around the axis, primitives' LatheGeometry as a form. Its smoothed normals bend across the profile's
    // points where it turns by less than the smoothing angle (at a point on the axis towards the axis), its surface
    // normals are the segments'. Its texture coordinates: u around the axis as on a cylinder, v along the closed
    // profile by its length, from its start on the axis (0) to its end there (1).
    class Lathe : public Form
    {
    public:
        // The most points of a profile; those beyond are left out
        static constexpr ASizeT MaxPoints = LatheGeometry::MaxPoints;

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

        // Its pieces and its test (primitives)
        LatheGeometry geometry;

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

        [[nodiscard]] SurfaceDifferentials
        differentialsAt(const RayCast& rayCast, const FacetIntersection& hit) const noexcept override;

        // Over the hit's segment, by the smoothed normals of its ends
        [[nodiscard]] bool
        smoothPointAt(const FacetIntersection& hit, SmoothPoint& pointOut) const noexcept override;

        // Its pieces' test, 8 at a time, and the spans' merge
        [[nodiscard]] Float getIndividualIntersectionCosts() const noexcept override;

    private:
        // Where a hit on it lies: the unit direction out from the axis there, its radius and height, the segment (the
        // nearest one with the hit's normal, or its opposite where the profile crosses itself: reversed; null: none)
        // and the share of the way along it
        struct ProfilePlace
        {
            Float4 outwards;
            Float2 place;
            const Segment* segment;
            Float share;
            bool reversed;
        };

        std::vector<Segment> segments;
        Float profileLength;

        [[nodiscard]] ProfilePlace placeOf(const FacetIntersection& hit) const noexcept;

        void surfaceAt(
            const RayCast& rayCast, Float distance, UInt_32 surface, FacetIntersection& intersectionOut
        ) const noexcept;
    };
}
