#pragma once

#include <vectorization.h>

namespace raytracer::spectral
{
    using namespace vectorization;

    // What upsampling RGB colours to spectra needs of one set of 8 wavelengths, computed once per set: the wavelengths
    // over the visible range for Jakob and Hanika's sigmoid spectra (SigmoidTable), and D65 for lights
    struct RGBUpsampling
    {
        // (wavelength - LAMBDA_MIN) / LAMBDA_RANGE, 0 and 1 beyond the visible range
        Float8 normalized;

        // What rgbToIlluminant multiplies a colour's spectrum by: D65, the white of sRGB, scaled so that the light of
        // white (1, 1, 1) has luminance 1
        Float8 illuminant;
    };

    [[nodiscard]] RGBUpsampling upsamplingAt(const Float8& wavelengths) noexcept;

    // Upsamples an RGB reflectance (a diffusion, a specular colour, the specular lobe's weight, a transmittance): Jakob
    // and Hanika's sigmoid spectrum of the colour, its channels clamped to [0, 1] (as Mitsuba's lookup does), whose
    // colour under D65 is the colour's, within [0, 1] at every wavelength (a surface reflects no more than it gets).
    // Greys (and black) are flat: their value at every wavelength, white 1.
    Float8 rgbToReflectance(const Float4& rgb, const RGBUpsampling& upsampling) noexcept;

    // Upsamples an RGB value without an upper bound (the mean free paths of subsurface scattering): the colour per
    // twice its largest channel as a reflectance, times twice that channel (pbrt-v4's RGBUnboundedSpectrum: a smooth
    // spectrum of a colour no brighter than half of white, scaled; a value times s is the spectrum times s). Negative
    // channels count as 0; greys are flat.
    Float8 rgbToUnbounded(const Float4& rgb, const RGBUpsampling& upsampling) noexcept;

    // Upsamples an RGB light (an emittance, a background's radiance, the ambient light) as the light that a surface of
    // that colour reflects under D65: rgbToUnbounded times D65, so that white (1, 1, 1) is D65 of luminance 1 and
    // displays as sRGB (1, 1, 1), and the colour of a light is its RGB (pbrt-v4's RGBIlluminantSpectrum). Values above
    // 1 scale the light, they aren't clamped.
    Float8 rgbToIlluminant(const Float4& rgb, const RGBUpsampling& upsampling) noexcept;

    // A colour prepared for upsampling where it stays the same (a material's constant channel, a background): the
    // coefficients of its sigmoid spectrum, and in w the scale of that spectrum (a grey: the coefficients 0, whose
    // sigmoid is 1/2 at every wavelength, and twice its value). colourSpectrum gives for it what rgbToReflectance or
    // rgbToUnbounded give for the RGB, bit for bit, without the tables' lookup (10 of their 12 ns).
    Float4 reflectanceColour(const Float4& rgb) noexcept;
    Float4 unboundedColour(const Float4& rgb) noexcept;

    // The spectrum of a prepared colour (as a light, rgbToIlluminant's, times the upsampling's illuminant)
    Float8 colourSpectrum(const Float4& colour, const RGBUpsampling& upsampling) noexcept;
}
