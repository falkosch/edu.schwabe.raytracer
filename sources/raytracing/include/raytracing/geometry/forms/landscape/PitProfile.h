#pragma once

#include "GroundPit.h"

#include <vectorization.h>

namespace raytracer
{
    using namespace vectorization;

    // How a pit and its mound change the ground, at 8 points of a landscape at a time
    class PitProfile
    {
    public:
        // How far a tree turns about a line beside its foot as it falls, by its plate's radius (damageTree, too)
        static constexpr auto Hinge = static_cast<Float>(0.5);

        explicit PitProfile(const GroundPit& pit) noexcept;

        // By how much the ground lies higher (the mound) or lower (below 0: the pit) than before
        [[nodiscard]] Float8 shift(const Float8& xs, const Float8& zs) const noexcept;

        // Where the pit or the mound shows bare earth
        [[nodiscard]] Float8::VectorBoolType bare(const Float8& xs, const Float8& zs) const noexcept;

        // The middle (x, z) of a circle that holds both, and its radius
        [[nodiscard]] Float2 getMiddle() const noexcept;
        [[nodiscard]] Float getReach() const noexcept;

    private:
        Float2 foot;
        // the way of the fall, and its plate's radius
        Float2 way;
        Float radius;
        Float crumbled;
        Float depth;
        Float height;
        Float covered;

        // How deep in the pit and how high on the mound the points are, as shares of the deepest and the highest
        // point, 0 outside
        void shares(const Float8& xs, const Float8& zs, Float8& pitOut, Float8& moundOut) const noexcept;
    };
}
