#pragma once

#include <vectorization.h>

namespace raytracer::spectral
{
    using namespace vectorization;

    struct CmfSample
    {
        Float8 xBar;
        Float8 yBar;
        Float8 zBar;
    };

    [[nodiscard]] CmfSample cmfAt(const Float8& wavelengths) noexcept;

    // How visible each wavelength is: the largest of the three functions there, each per its own peak (1 at x-bar's,
    // y-bar's and z-bar's peaks, about 0.01 at 700 nm and 0.004 at 380)
    [[nodiscard]] Float8 visibilityAt(const CmfSample& cmf) noexcept;
}
