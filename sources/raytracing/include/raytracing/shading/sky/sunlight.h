#pragma once

#include "../LightInfo.h"
#include "../spectral/TabulatedSpectrum.h"
#include "SkyLight.h"

#include <vectorization.h>

#include <functional>
#include <memory>

namespace raytracer::sky
{
    using namespace vectorization;

    // The Sun's surface temperature (K)
    constexpr auto SunKelvin = static_cast<Float>(5772);

    // The factor of radiances in W / (m^2 sr nm) that shows a white surface facing up white (its luminance pi) under
    // SkyShader::WhiteIlluminance: the scale of all light of a sky of brightness 1
    [[nodiscard]] Float skyExposure() noexcept;

    // A light's values from 300 to 1170 nm, what the eye and the sensors see, every 10 nm
    [[nodiscard]] spectral::TabulatedSpectrum tabulatedLight(const std::function<Float8(const Float8&)>& lightAt);

    // The luminance of a light's spectrum (spectrumToXYZ's Y)
    [[nodiscard]] Float luminanceOf(const spectral::TabulatedSpectrum& light) noexcept;

    // The colour of a light's spectrum in linear sRGB, no channel below 0
    [[nodiscard]] Float4 displayRGB(const spectral::TabulatedSpectrum& light);

    // The Sun's light outside the air on a surface facing it at the wavelengths (nm), a blackbody's, in a sky's scale
    [[nodiscard]] Float8 sunlight(const Float8& wavelengths) noexcept;

    // A sun's light outside the air per the Sun's (SkyLight::perSunlight), a blackbody's of its temperature (K);
    // size: how large it looks per the Sun from the Earth. Null for the Sun's own
    [[nodiscard]] std::shared_ptr<const spectral::TabulatedSpectrum> perSunlightOf(Float temperature, Float size);

    // The light as a directional light without air before it, times the brightness: a sun's with its disc shown
    [[nodiscard]] LightInfo lightWithoutAir(const SkyLight& light, Float brightness);
}
