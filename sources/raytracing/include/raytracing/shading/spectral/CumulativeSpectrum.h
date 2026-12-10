#pragma once

#include "SpectralLine.h"

#include <vectorization.h>

#include <array>
#include <span>

namespace raytracer::spectral
{
    using namespace vectorization;

    // A spectrum by its integral, tabulated every Step nm from First to Last (linear between, held beyond): its mean
    // over a band of wavelengths is the difference of two lookups per the band's width. A line (a laser's, a gas
    // discharge's) is a step of the integral, a narrow band a steep slope: taken as their mean over the band that each
    // of a context's wavelengths stands for (SpectralContext::bandwidth), they keep their light where they fall between
    // the wavelengths, which a spectrum taken at the wavelengths alone would miss. The factories scale it to a
    // luminance of 1 (where it has any). A value of 4 KB (8 KB in double precision): built without allocating.
    struct CumulativeSpectrum
    {
        static constexpr auto First = static_cast<Float>(330);
        static constexpr auto Step = static_cast<Float>(0.5);
        static constexpr ASizeT Size = 1008;
        static constexpr auto Last = First + Step * static_cast<Float>(Size - 1);

        // The integral from First to First + i * Step, in blocks of 8
        alignas(YMM_ALIGNMENT) std::array<Float, Size> integral{};

        // The mean over the band of the width (nm, above 0) around each of the wavelengths. Within the visible range
        // (LAMBDA_MIN to LAMBDA_MAX), a band of a wavelength less than a width from an end reaches that end: the bands
        // of a pixel's contexts (its sub-samples' strata, shifted by its hero wavelengths' offset within them, less
        // than half a band) tile the range, so that each pixel sees a line within it once and none beyond it
        [[nodiscard]] Float8 meanAt(const Float8& wavelengths, Float width) const noexcept;

        // Its XYZ per the integral of y-bar, in steps of 1 nm over the wavelengths the raytracer takes (380 to 780 nm,
        // its colour matching functions): Y is its luminance, its mean weighted by y-bar, as the lights' factories take
        // it (LightInfo: a brightness of X gives a spectrum of luminance X)
        [[nodiscard]] Float4 xyz() const noexcept;

        // A table of values every step nm from first on, linear between them and 0 beyond them (the CIE's tables)
        [[nodiscard]] static CumulativeSpectrum
        ofTable(Float first, Float step, std::span<const Float> values) noexcept;

        // Lines, each a step of the integral at its wavelength (within Step)
        [[nodiscard]] static CumulativeSpectrum ofLines(std::span<const SpectralLine> lines) noexcept;

        // A Gaussian band around the peak (nm) of the full width at half its maximum (nm): an LED's, a laser's where
        // the width is 0 (a line)
        [[nodiscard]] static CumulativeSpectrum narrowBand(Float peak, Float width) noexcept;

    private:
        // Scales the integral to a luminance of 1, where it has any
        void normalize() noexcept;
    };
}
