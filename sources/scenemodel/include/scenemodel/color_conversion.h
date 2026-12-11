#pragma once

#include "Color.h"

#include <memory>

namespace scenemodel
{
    using namespace vectorization;

    // The temperatures a Blackbody colour is clamped to, in Kelvin
    inline constexpr auto MinKelvin = static_cast<Float>(1000);
    inline constexpr auto MaxKelvin = static_cast<Float>(40000);

    // The sRGB transfer function (IEC 61966-2-1) per channel, mirrored for negative values
    Float3 srgbToLinear(const Float3& encoded) noexcept;
    Float3 linearToSRGB(const Float3& linear) noexcept;

    // Hue in degrees, saturation and value of RGB values, and back
    Float3 hsvToRGB(const Float3& hsv) noexcept;
    Float3 rgbToHSV(const Float3& rgb) noexcept;

    // Linear sRGB (Rec. 709 primaries, D65 white) and CIE XYZ, by the raytracer's matrices (color/primaries.h)
    Float3 linearSRGBToXYZ(const Float3& rgb) noexcept;
    Float3 xyzToLinearSRGB(const Float3& xyz) noexcept;

    // CIE XYZ and xyY (chromaticity, luminance); black has the chromaticity of D65
    Float3 xyzToXyY(const Float3& xyz) noexcept;
    Float3 xyYToXYZ(const Float3& xyY) noexcept;

    // Blackbody, D65, IlluminantA, Lamp, NarrowBand or Emission: colours of a spectrum rather than of values, at
    // luminance 1 (a measured Spectrum has the luminance of its colour)
    [[nodiscard]] bool isSpectral(ColorSpace space) noexcept;

    // The XYZ of a measured spectrum's colour: the light of D65 it reflects, Y per D65's (1 for a reflectance of 1),
    // integrated against the CIE 1931 colour matching functions in steps of 1 nm over the visible range
    Float3 spectrumXYZ(const SpectrumTable& table) noexcept;

    // The spectrum the raytracer upsamples the colour's linear sRGB to as a reflectance (Jakob and Hanika's sigmoid
    // spectra, within [0, 1], spectral::rgbToReflectance; a colour brighter than white as its proportions, scaled),
    // every 10 nm from 380 to 780 nm: a colour picked in another space as a spectrum
    [[nodiscard]] std::shared_ptr<const SpectrumTable> reflectanceSpectrumOf(const Color& color);

    // The XYZ of a measured emission (ColorSpace::Emission) at luminance 1
    Float3 emissionXYZ(const SpectrumTable& table) noexcept;

    // The colour's light as a measured emission, every 5 nm from 380 to 780 nm, its highest value 1: a spectral space's
    // own spectrum (a lamp's and a band's means over each value's tent, so that lines keep their light), a measured
    // spectrum's D65 through it, any other colour D65 through the reflectance it upsamples to (reflectanceSpectrumOf)
    [[nodiscard]] std::shared_ptr<const SpectrumTable> emissionSpectrumOf(const Color& color);

    // The XYZ of a lamp's spectrum at luminance 1
    Float3 lampXYZ(raytracer::spectral::Lamp lamp) noexcept;

    // The lamp whose chromaticity is nearest to the colour's (in CIE 1960 uv)
    [[nodiscard]] raytracer::spectral::Lamp nearestLamp(const Float3& xyz) noexcept;

    // The XYZ of a spectral space's spectrum at luminance 1 (Blackbody at the temperature, clamped to MinKelvin to
    // MaxKelvin), integrated over the visible range against the CIE 1931 colour matching functions
    Float3 illuminantXYZ(ColorSpace space, Float kelvin) noexcept;

    // The temperature of the blackbody whose chromaticity is nearest to the colour's (in CIE 1960 uv), MinKelvin to
    // MaxKelvin
    [[nodiscard]] Float correlatedColorTemperature(const Float3& xyz) noexcept;

    // The luminance (Y) of linear sRGB values
    [[nodiscard]] Float luminance(const Float3& linearSRGB) noexcept;

    // The colour's XYZ and linear sRGB: a spectral colour at luminance 1
    Float3 toXYZ(const Color& color) noexcept;
    Float3 toLinearSRGB(const Color& color) noexcept;

    // The colour picked in another space: the same colour where the space can show it (Blackbody: the correlated
    // temperature; D65 and IlluminantA: their own colour; Lamp: the lamp of the nearest chromaticity; NarrowBand: the
    // band of the colour's hue as far from white as the colour, or as near as a band of the hue comes; Spectrum: its
    // reflectance spectrum, reflectanceSpectrumOf), at luminance 1 when coming from a spectral space
    [[nodiscard]] Color convertColor(const Color& color, ColorSpace space);
}
