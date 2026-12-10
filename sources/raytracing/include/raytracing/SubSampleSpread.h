#pragma once

#include <vectorization.h>

namespace raytracer
{
    using namespace vectorization;

    // The spread of a pixel's sub-samples for adaptive sampling (RaytraceBaseParameters::adaptiveRounds): the count,
    // sum and sum of squares of their luminance as display values
    struct SubSampleSpread
    {
        Float count;
        Float sum;
        Float sumOfSquares;

        SubSampleSpread() noexcept;

        // A sub-sample of the color (sRGB-linear)
        void add(const Float4& rgb) noexcept;

        // The standard error of the sub-samples' mean, 0 for fewer than two
        [[nodiscard]] Float error() const noexcept;

        // The luminance of the color (sRGB-linear) as a display value: compressed like the shoulder of a filmic view
        // transform (y / (1 + y)) and encoded with the exponent 1 / 2.2, in [0, 1)
        [[nodiscard]] static Float displayValue(const Float4& rgb) noexcept;

        // The luminance of the color (sRGB-linear), at least 0
        [[nodiscard]] static Float luminanceOf(const Float4& rgb) noexcept;

        // The luminance (at least 0) as a display value (displayValue's)
        [[nodiscard]] static Float displayValueOf(Float luminance) noexcept;

        // The standard error of a pixel's mean in display values, from the luminances of its count sub-samples paired
        // with those of another pixel's sub-samples at the same hero wavelengths (blocks of 8, 0 beyond the count):
        // each difference spreads by twice a sub-sample's variance, wavelengths that its stratum alone holds (a lamp's
        // line in a full render) apart. The spread of the pixel's own sub-samples would count those as noise: a
        // line-lit pixel's sub-samples are 0 but one, which carries the line at their count times its share. The
        // linear error goes into display values by the secant of displayValueOf across it
        [[nodiscard]] static Float pairedError(
            const Float8* pixel, const Float8* partner, ASizeT blocks, ASizeT count
        ) noexcept;
    };
}
