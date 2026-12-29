#pragma once

#include "wavelengths.h"

namespace raytracer::spectral
{
    using namespace vectorization;

    // The wavelengths that a frame's contexts sample (nm), a sensor's or the observer's: the visible ones by default.
    // The 8 lanes of a context lie a step apart, an eighth of the width
    struct WavelengthRange
    {
        Float first{LAMBDA_MIN};
        Float width{LAMBDA_RANGE};

        [[nodiscard]] Float last() const noexcept;

        [[nodiscard]] Float step() const noexcept;

        // Whether it is the observer's, from LAMBDA_MIN to LAMBDA_MAX
        [[nodiscard]] bool isVisible() const noexcept;

        // Whether it lies where what objects emit by their temperature outshines all light: from 3 micrometres on
        [[nodiscard]] bool isThermal() const noexcept;

        // The hero wavelength at the share of the first step (0 to 1), by which the contexts of a frame differ. For
        // heat the middle whatever the share: what emits by its temperature has a smooth spectrum, which 8 fixed
        // wavelengths take as well, and by wavelengths of their own the contexts read a blackbody of 50 degrees Celsius
        // as 49.3 to 50.7 (each is exact at the reference temperature alone): a pattern over the pixels, plain to see
        // in an image of a few degrees
        [[nodiscard]] Float heroAt(Float share) const noexcept;

        [[nodiscard]] bool operator==(const WavelengthRange&) const noexcept = default;
    };

    // The 8 wavelengths a step apart from the hero's on, those beyond the range's end wrapped around to its start
    [[nodiscard]] Float8 wavelengthsAt(Float heroLambda, const WavelengthRange& range) noexcept;
}
