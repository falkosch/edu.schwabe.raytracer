#pragma once

#include "../geometry/forms/Form.h"

#include <vectorization.h>

#include <optional>

namespace raytracer
{
    using namespace vectorization;
    using namespace primitives;

    // A torus, capped torus or link as the shape of a light (FormLightGeometry): a tube around a line in the plane y =
    // 0, in parts of circles and straight ones, with half balls at its open ends. It isn't convex, so it lights from
    // the points of its surface that face the point it lights: across the tube evenly in the angle they are seen under,
    // along it by the squared distance to its center line (Kulla and Fajardo 2012, "Importance Sampling Techniques for
    // Path Tracing in Participating Media", for the straight parts; the same for circles), where it is near half of
    // them by that to its surface. So each brings about the same light. Parts of the tube that hide others do so as any
    // object, by the shadow rays.
    struct TubeEmitter
    {
        enum class PartKind
        {
            // around a center, halfExtent (an angle) to both sides of the direction
            Arc,
            // across the direction, halfExtent to both sides of it
            Line,
            // the half of a ball on the side of the direction
            End,
        };

        // A part of the tube: of a circle of the radius around the center, a line that far from it along the direction,
        // a ball around the center
        struct Part
        {
            Float4 center{};
            Float4 direction{};
            Float radius{};
            Float halfExtent{};
            PartKind kind{};
        };

        static constexpr ASizeT MaxParts = 4;
        static constexpr auto NearReach = static_cast<Float>(8);

        // A part as a point sees it
        struct SeenPart
        {
            // its share of the samples and where that begins
            Float share{};
            Float start{};

            // The squared distance to the center line where it is nearest (with the whole circle), and by how much it
            // grows per versine of the angle from there (a circle) or squared length (a line: 1)
            Float nearest{};
            Float growth{};

            // The point relative to the part's center: its direction across the axis, how far it lies there (a line:
            // from the line, along the part's direction; an end: the direction to its center and the distance) and
            // above the plane; a line: how far along it
            Float4 outwards{};
            Float across{};
            Float height{};
            Float along{};

            // Where the part begins and ends from there: sines and cosines of half the angles (x, y), or the lengths;
            // closed for a whole circle, which has neither
            Float4 endSines{};
            Float4 endCosines{};

            // the sample variable along it, by the center line's distance: where it begins and how far it goes
            Float first{};
            Float span{};

            // Half the angle the tube is seen under in that section (0 from within it), and whether the distance of its
            // surface differs there from the center line's: within NearReach times its radius
            Float halfWidth{};
            bool isNear{};
            bool closed{};
        };

        // What a point sees of the tube, whether it faces it or not
        struct View
        {
            SeenPart parts[MaxParts];
        };

        // Points of the tube relative to the point that sees them, and the solid angle per unit of the two sample
        // variables there (1 / density), 0 for a point that doesn't light it
        struct Samples
        {
            Float3x8 toPoints;
            Float8 solidAngles;
        };

        // Points of the tube's surface, their normals, and the area per unit of the two sample variables there
        struct SurfacePoints
        {
            Float3x8 points;
            Float3x8 normals;
            Float8 areas;
        };

        Part parts[MaxParts];
        ASizeT partCount;
        Float tubeRadius;

        // The form's, or none if it isn't one of these
        [[nodiscard]] static std::optional<TubeEmitter> of(const Form& form) noexcept;

        [[nodiscard]] View viewFrom(const Float4& point) const noexcept;

        // The points for 8 values of two sample variables in [0, 1). The points on an end's ball count from the middle
        // of the ball on, over the edge width times its radius around it bit by bit: so that the light of few fixed
        // points doesn't change in steps where one of them comes into view.
        [[nodiscard]] Samples
        sample(const View& view, const Float8& xiX, const Float8& xiY, Float edgeWidth) const noexcept;

        // The density per solid angle with which sample gives the point of the surface, relative to the view's
        [[nodiscard]] Float density(const View& view, const Float4& point, const Float4& toPoint) const noexcept;

        // Points all over the surface for 8 values of two sample variables in [0, 1)
        [[nodiscard]] SurfacePoints surfacePoints(const Float8& xiX, const Float8& xiY) const noexcept;
    };
}
