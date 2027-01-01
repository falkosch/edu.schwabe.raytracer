#pragma once

#include <vectorization.h>

#include <vector>

namespace shading
{
    using namespace vectorization;

    // The opening of a lens: a circle of the radius 1, or with three or more blades the regular polygon whose corners
    // lie on it (the first at the angle of its rotation, counterclockwise). What is out of focus blurs into its shape
    // (Cook 1986, "Stochastic Sampling in Computer Graphics", 5.2), and the light that its edge bends draws the rays
    // around bright lights.
    class ApertureShape
    {
    public:
        // blades: below 3 a circle; rotation: the first corner's angle in radians
        explicit ApertureShape(UInt_32 blades = Zero<UInt_32>(), Float rotation = Zero<Float>());

        [[nodiscard]] bool isRound() const noexcept;

        [[nodiscard]] UInt_32 blades() const noexcept;

        // The polygon's corners (x, y; z and w are 0), the first once more at the end; none for a circle
        [[nodiscard]] const std::vector<Float4, AlignedAllocator<Float4>>& corners() const noexcept;

        // The opening's area (the circle's: pi)
        [[nodiscard]] Float area() const noexcept;

        // The point of the opening for two uniform numbers xi (in xy), as (x, y, 0, 0): evenly over its area, and
        // without jumps, so that numbers that are well spread over the square stay so over the opening. Shirley and
        // Chiu's concentric mapping gives a radius and an angle; in a polygon the angle runs evenly along the outline,
        // and the radius is the share of the way from the middle to the outline's point there.
        Float4 point(const Float4& xi) const noexcept;

    private:
        std::vector<Float4, AlignedAllocator<Float4>> outline;
        Float4 bladeCount;
    };
}
