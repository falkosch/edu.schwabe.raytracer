#pragma once

#include <vectorization.h>

namespace raytracer::sky
{
    using namespace vectorization;

    // A ball that may stand between a body and its light and throw its shadow there: the planet before its moon's sun
    // (a lunar eclipse), or another moon. Lengths are in the body's radii
    struct BodyShadow
    {
        // Its middle from the body's, in the world's directions, and its radius
        Float4 center;
        Float radius;
        // How high its air reaches (the height over which it thins to 1/e, in its own radii: the Earth's 0.00126); 0
        // without air. Air bends some of the light into the shadow, red as the evening's: the eclipsed Moon's
        Float airHeight{};

        // The share of a light's that arrives at a point (from the body's middle), by the wavelength (nm): direction,
        // the unit one towards the light; angularRadius, the light's from there; the shadow's edge isn't sharper than
        // the footprint
        [[nodiscard]] Float8 lightAt(
            const Float4& point, const Float4& direction, Float angularRadius, Float footprint,
            const Float8& wavelengths
        ) const noexcept;

        // Whether the shadow meets what lies within the reach of the body's middle
        [[nodiscard]] bool reaches(const Float4& direction, Float angularRadius, Float reach) const noexcept;
    };
}
