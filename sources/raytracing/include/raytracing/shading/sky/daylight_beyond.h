#pragma once

#include <vectorization.h>

namespace raytracer::sky
{
    using namespace vectorization;

    // How daylight goes on beyond the bands of the sky model (320 to 720 nm, HosekWilkieSky), at the wavelengths (nm)
    // per its light at the nearest band: 1 between the bands' ends, below 300 nm as there, 0.0054 of the sun's, beyond
    // 1110 nm as there. By the reference spectra of ASTM G173-03 (a clear day at an air mass of 1.5, 1.42 cm of water):
    // ozone ends it below 320 nm, oxygen dims it at 760 nm, water around 820 and from 910 to 980 nm, where it drowns an
    // illuminator the least. The sun's height doesn't change it here
    [[nodiscard]] Float8 sunBeyond(const Float8& wavelengths) noexcept;

    // The sky's: what the global light has beside the sun's direct light. It falls faster in the infrared than the
    // sun's (Rayleigh's scattering), so the infrared sky is dark
    [[nodiscard]] Float8 skyBeyond(const Float8& wavelengths) noexcept;
}
