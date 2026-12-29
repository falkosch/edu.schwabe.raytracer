#pragma once

#include "SpectralLine.h"
#include "WavelengthRange.h"

#include <vectorization.h>

#include <array>
#include <span>

namespace raytracer::spectral
{
    using namespace vectorization;

    // A spectrum by its integral and the integral of that, tabulated every Step nm from First to Last (linear between,
    // held beyond): its mean over a band of wavelengths is the difference of two lookups of the integral per the
    // band's width, its mean weighted by a tent around a wavelength the second difference of three lookups of the
    // double integral. A line (a laser's, a gas discharge's) is a step of the integral, a narrow band a steep slope:
    // taken as their mean over the tent that each of a context's wavelengths stands for (SpectralContext::bandwidth),
    // they keep their light where they fall between the wavelengths, which a spectrum taken at the wavelengths alone
    // would miss. The factories scale it to a luminance of 1 (where it has any). It covers the wavelengths of every
    // sensor (SensorResponse), the visible ones among them. A value of 26 KB (39 KB in double precision): built without
    // allocating.
    struct CumulativeSpectrum
    {
        static constexpr auto First = static_cast<Float>(300);
        static constexpr auto Step = static_cast<Float>(0.5);
        static constexpr ASizeT Size = 1608;
        static constexpr auto Last = First + Step * static_cast<Float>(Size - 1);

        // The integral up to First + i * Step, in blocks of 8 (a table's from 330 nm on, below 0 before)
        alignas(YMM_ALIGNMENT) std::array<Float, Size> integral{};

        // The integral of the integral less its value at LAMBDA_MIN, from LAMBDA_MIN to First + i * Step (0 before
        // LAMBDA_MIN), less that of the spectrum's mean over the visible range (meanLevel), in blocks of 8: the visible
        // range's part, which meanAt takes. Less the mean's quadratic, it stays small where the spectrum is even, and
        // its second differences keep their digits
        alignas(YMM_ALIGNMENT) std::array<Float, Size> doubleIntegral{};

        // The integral of the integral less its first value, from First on: for the other ranges
        alignas(YMM_ALIGNMENT) std::array<Float_64, Size> fullDoubleIntegral{};

        // The spectrum's mean over the visible range
        Float meanLevel{};

        // The mean weighted by a tent of the half-width (nm, above 0) around each of the wavelengths, the integral of
        // the spectrum times max(0, 1 - |lambda - wavelength| / halfWidth) / halfWidth: within the visible range
        // (LAMBDA_MIN to LAMBDA_MAX), the spectrum mirrored at its ends, so that nothing beyond them counts and a tent
        // that reaches over an end takes what lies inside it twice. The tents of a lattice of wavelengths whose
        // half-width is a whole number of its steps sum to the same at every wavelength and reproduce it linearly: the
        // lattice of a pixel's wavelengths (its sub-samples' strata, the lanes 50 nm apart) shares a line's light among
        // the wavelengths near it by their distance, so that each pixel sees all of it and, to first order, at its own
        // wavelength (a box of the strata's width would see it at the mean of the strata it covers, a fixed shift)
        [[nodiscard]] Float8 meanAt(const Float8& wavelengths, Float halfWidth) const noexcept;

        // That within any range from First to Last, the spectrum mirrored at the range's ends
        [[nodiscard]] Float8
        meanAt(const Float8& wavelengths, Float halfWidth, const WavelengthRange& range) const noexcept;

        // Its XYZ per the integral of y-bar, in steps of 1 nm over the wavelengths the raytracer takes (380 to 780 nm,
        // its colour matching functions): Y is its luminance, its mean weighted by y-bar, as the lights' factories take
        // it (LightInfo: a brightness of X gives a spectrum of luminance X)
        [[nodiscard]] Float4 xyz() const noexcept;

        // A table of values every step nm from first on, linear between them and 0 beyond them (the CIE's tables)
        [[nodiscard]] static CumulativeSpectrum
        ofTable(Float first, Float step, std::span<const Float> values) noexcept;

        // A measured table every step nm from first on (a reflectance, a transmittance) as it is: linear between the
        // values, held beyond them, not scaled. Its mean over a tent is what a surface of it reflects at a context's
        // wavelength (SpectralContext::colorSpectra)
        [[nodiscard]] static CumulativeSpectrum
        measured(Float first, Float step, std::span<const Float> values) noexcept;

        // Lines, each a step of the integral at its wavelength (within Step)
        [[nodiscard]] static CumulativeSpectrum ofLines(std::span<const SpectralLine> lines) noexcept;

        // A Gaussian band around the peak (nm) of the full width at half its maximum (nm): an LED's, a laser's where
        // the width is 0 (a line). One whose peak isn't visible (an infrared or ultraviolet illuminator's) has no
        // luminance to scale it to: it has the power of a flat spectrum of 1 over the visible range, whose luminance is
        // 1, and nothing of it lies within that range
        [[nodiscard]] static CumulativeSpectrum narrowBand(Float peak, Float width) noexcept;

    private:
        // The integral of a table every step nm from first on, linear between its values, beyond them 0 or held
        [[nodiscard]] static CumulativeSpectrum
        integrated(Float first, Float step, std::span<const Float> values, bool held) noexcept;

        // Scales the integral to a luminance of 1, where it has any, and integrates it again (doubleIntegral)
        void normalize() noexcept;

        // Integrates the integral again (doubleIntegral, meanLevel, fullDoubleIntegral)
        void integrateAgain() noexcept;

        void scaleIntegral(Float factor) noexcept;

        // The integral at the wavelengths and its integral from First on (fullDoubleIntegral), exact between the grid
        // points too, where the integral is linear
        struct Integrals
        {
            Float8_64 once;
            Float8_64 twice;
        };

        [[nodiscard]] Integrals integralsAt(const Float8_64& wavelengths) const noexcept;

        // The mean over the band from each of the wavelengths less half the width to them plus half of it
        [[nodiscard]] Float8 boxMeanAt(const Float8& wavelengths, Float width) const noexcept;
    };
}
