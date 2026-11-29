#pragma once

#include "Color.h"

namespace scenemodel
{
    using namespace vectorization;

    // The temperatures a Blackbody colour is clamped to, in Kelvin
    inline constexpr Float MinKelvin = 1000.f;
    inline constexpr Float MaxKelvin = 40000.f;

    // The sRGB transfer function (IEC 61966-2-1) per channel, mirrored for negative values
    Vector3 srgbToLinear(const Vector3& encoded);
    Vector3 linearToSRGB(const Vector3& linear);

    // Hue in degrees, saturation and value of RGB values, and back
    Vector3 hsvToRGB(const Vector3& hsv);
    Vector3 rgbToHSV(const Vector3& rgb);

    // Linear sRGB (Rec. 709 primaries, D65 white) and CIE XYZ, by the raytracer's matrices (color/primaries.h)
    Vector3 linearSRGBToXYZ(const Vector3& rgb);
    Vector3 xyzToLinearSRGB(const Vector3& xyz);

    // CIE XYZ and xyY (chromaticity, luminance); black has the chromaticity of D65
    Vector3 xyzToXyY(const Vector3& xyz);
    Vector3 xyYToXYZ(const Vector3& xyY);

    // Blackbody, D65 or IlluminantA: colours of a spectrum rather than of values
    bool isSpectral(ColorSpace space);

    // The XYZ of a spectral space's spectrum at luminance 1 (Blackbody at the temperature, clamped to MinKelvin to
    // MaxKelvin), integrated over the visible range against the CIE 1931 colour matching functions
    Vector3 illuminantXYZ(ColorSpace space, Float kelvin);

    // The temperature of the blackbody whose chromaticity is nearest to the colour's (in CIE 1960 uv), MinKelvin to
    // MaxKelvin
    Float correlatedColorTemperature(const Vector3& xyz);

    // The luminance (Y) of linear sRGB values
    Float luminance(const Vector3& linearSRGB);

    // The colour's XYZ and linear sRGB: a spectral colour at luminance 1
    Vector3 toXYZ(const Color& color);
    Vector3 toLinearSRGB(const Color& color);

    // The colour picked in another space: the same colour where the space can show it (Blackbody: the correlated
    // temperature; D65 and IlluminantA: their own colour), at luminance 1 when coming from a spectral space
    Color convertColor(const Color& color, ColorSpace space);
}
