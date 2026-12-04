#pragma once

#include "../geometry/forms/Form.h"

#include <vectorization.h>

#include <optional>

namespace raytracer
{
    using namespace vectorization;
    using namespace primitives;

    // A convex form as the shape of a light (FormLightGeometry): the hull of the balls whose centers run around two
    // circles about the y axis, one at each end, the bottom's in x and the top's in y (a capped cone has circles and no
    // balls, a round cone balls and no circles, a rounded cylinder both, a sphere one ball), everywhere in a box (a
    // round box's core, else a point); or the quartic sphere, which has no such balls. A uniformly glowing convex solid
    // lights a point as its outline seen from there does; SpotLightPatch finds that outline by the points that lie
    // farthest out in some directions.
    struct ConvexEmitter
    {
        Float4 circleRadii;
        Float4 heights;
        Float4 ballRadii;
        Float4 core;

        // a disc, which glows from its front (+y)
        bool oneSided;

        // the quartic sphere (the balls' radius 1 is its extent)
        bool quartic{false};

        // The outline is a polygon of so many corners, the circles' and balls' radii scaled so that it has the area of
        // a round one: sqrt(2 pi / (n sin(2 pi / n)))
        static constexpr ASizeT OutlineCorners = 32;

        // The form's, or none if it isn't one of these
        [[nodiscard]] static std::optional<ConvexEmitter> of(const Form& form) noexcept;

        // Half its size along x, y and z (w 0)
        [[nodiscard]] Float4 halfExtents() const noexcept;

        // The point that lies farthest out in each of 8 directions of any length, on the outline's scaled circles and
        // balls
        [[nodiscard]] Float3x8 supportPoints(const Float3x8& directions) const noexcept;

        // From a point to the center of the ball that comes nearest to it (for the quartic sphere against its normal,
        // where the line from the point to its center meets it): the normal of a plane that separates the point from
        // the solid. w is positive for a point outside, how far the ball stays away.
        [[nodiscard]] Float4 toNearestCenter(const Float4& point) const noexcept;
    };
}
