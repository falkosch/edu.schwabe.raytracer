#pragma once

#include "wavelengths.h"

namespace raytracer
{
    struct RGBS;
}

namespace raytracer::spectral
{
    using namespace vectorization;

    struct [[nodiscard]] Spectrum
    {
        Float8 data;

        static Spectrum zero() noexcept;

        static Spectrum constant(Float c) noexcept;
    };

    Spectrum monochromatic(Float heroLambda, Float targetLambda, Float intensity) noexcept;

    // Upsamples an RGB light (rgbToIlluminant: white is D65 of luminance 1)
    Spectrum fromRGB(Float heroLambda, const Float4& rgb) noexcept;

    // Variant that takes pre-computed wavelengths (skips wavelengthsAt). Use when sampling
    // multiple RGB inputs at the same heroLambda — hoist wavelengthsAt out of the loop.
    Spectrum fromRGB(const Float8& wavelengths, const Float4& rgb) noexcept;

    Spectrum fromRGBS(Float heroLambda, const RGBS& rgb) noexcept;

    [[nodiscard]] Float spectralMax(const SpectralVector& v) noexcept;

    [[nodiscard]] Float spectralMax(const Spectrum& s) noexcept;

    // Scales the spectrum down so that its largest value is at most limit, which keeps its colour; a limit of 0 or less
    // leaves it as it is
    Spectrum limitPeak(const Spectrum& s, Float limit) noexcept;

    // limitPeak by the spectrum's largest value weighed per wavelength (weights within (0, 1]; all 1 is limitPeak):
    // lower weights where light may peak higher than white light of its luminance (SpectralContext::clampWeights)
    Spectrum limitPeak(const Spectrum& s, const Spectrum& weights, Float limit) noexcept;

    // The spectrum at its wavelengths shifted by steps (-1 to 1) wavelength steps (DELTA_LAMBDA): linearly
    // interpolated between neighbouring lanes, the first and last lane held beyond. For wavelengths that ascend over
    // the lanes, those of a hero wavelength within a step of LAMBDA_MIN.
    Spectrum shiftWavelengths(const Spectrum& s, Float steps) noexcept;

    SpectralVector spectralExp(const SpectralVector& v) noexcept;

    Spectrum spectralMix(const Spectrum& a, const Spectrum& b, const SpectralVector& factor) noexcept;

    Spectrum operator+(const Spectrum& a, const Spectrum& b) noexcept;

    Spectrum operator-(const Spectrum& a, const Spectrum& b) noexcept;

    Spectrum operator-(const Spectrum& a) noexcept;

    Spectrum operator*(const Spectrum& a, const Spectrum& b) noexcept;

    Spectrum operator*(const Spectrum& a, const SpectralVector& weights) noexcept;

    Spectrum operator*(const Spectrum& a, Float scalar) noexcept;

    Spectrum operator*(Float scalar, const Spectrum& a) noexcept;

    Spectrum& operator+=(Spectrum& a, const Spectrum& b) noexcept;

    Spectrum& operator*=(Spectrum& a, const Spectrum& b) noexcept;

    Spectrum& operator*=(Spectrum& a, Float scalar) noexcept;
}
