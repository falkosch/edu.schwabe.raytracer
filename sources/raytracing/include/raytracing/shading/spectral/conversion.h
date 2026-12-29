#pragma once

#include "raytracing/shading/spectral/cmf.h"
#include "raytracing/shading/spectral/spectrum.h"
#include "raytracing/common/RGBS.h"

namespace raytracer::spectral
{
    // XYZ integration context: depends only on heroLambda, so it can be reused across
    // multiple spectrumToXYZ calls that share heroLambda.
    struct XYZContext
    {
        CmfSample cmf;
        Float rcpYBarSum{};
    };

    [[nodiscard]] XYZContext makeXYZContext(Float heroLambda) noexcept;

    // The context of spectra in 8 bins of 50 nm (SpectralImage): lane k weighs by its bin's integrals of the CIE
    // functions, the integral of y-bar over the visible range normalizes. A bin's value counts as constant over its
    // 50 nm, as the spectral OpenEXR layout converts a file (saveSpectralEXR); a flat spectrum of 1 has luminance 1
    [[nodiscard]] XYZContext makeBinnedXYZContext() noexcept;

    Float4 spectrumToXYZ(const Spectrum& s, const XYZContext& ctx) noexcept;

    // The spectrum's sums weighed by three functions at its wavelengths, in the lanes x, y and z
    [[nodiscard]] Float4
    weighedSums(const Spectrum& s, const Float8& first, const Float8& second, const Float8& third) noexcept;

    RGBS xyzToDisplayRGB(const Float4& xyz) noexcept;
}
