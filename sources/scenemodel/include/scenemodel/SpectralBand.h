#pragma once

#include <vectorization.h>

namespace scenemodel
{
    using namespace vectorization;

    // A Gaussian band of a parametric spectrum (SpectrumShape): its peak wavelength in nm, its full width at half
    // maximum in nm and its height at the peak. The shape's table takes a value every nm, which resolves a band of
    // MinWidth and wider (its integral within 1e-5); a line is a narrow band's (ColorSpace::NarrowBand)
    struct SpectralBand
    {
        static constexpr auto MinWidth = static_cast<Float>(2);

        Float peak{static_cast<Float>(550)};
        Float width{static_cast<Float>(30)};
        Float height{One<Float>()};

        [[nodiscard]] bool operator==(const SpectralBand&) const = default;
    };
}
