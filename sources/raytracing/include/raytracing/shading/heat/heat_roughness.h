#pragma once

#include <vectorization.h>

namespace raytracer
{
    using namespace vectorization;

    // The GGX alpha that a surface's roughness counts as at 10 micrometres. A surface scatters by its height's
    // deviation against the wavelength: of what it reflects, exp(-(4 pi deviation / wavelength)^2) goes as from a
    // mirror (Bennett and Porteus 1961; Rayleigh's criterion, a deviation of an eighth of the wavelength, leaves about
    // a tenth), so brushed metal, rough to the eye, mirrors heat. The alpha is a slope and tells no height: the
    // deviation of a random surface of that slope whose bumps are 10 micrometres long, half their length times the
    // alpha. The mirror's share takes its part off the alpha, one lobe in place of two
    [[nodiscard]] Float heatRoughness(Float roughness) noexcept;
}
