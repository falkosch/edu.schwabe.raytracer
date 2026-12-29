#pragma once

#include <vectorization.h>

namespace raytracer::spectral
{
    using namespace vectorization;

    // Where a surface's colour beyond the visible (ObjectShader::ChannelSpectrum::beyond) takes the place of its
    // visible one, per wavelength (nm) from 0 to 1. The near infrared's: it sets in over the red edge of vegetation,
    // 680 to 750 nm, 1 from there on
    [[nodiscard]] Float8 nearInfraredShare(const Float8& wavelengths) noexcept;

    // The ultraviolet's: it sets in from 420 down to 380 nm, 1 below
    [[nodiscard]] Float8 ultravioletShare(const Float8& wavelengths) noexcept;
}
