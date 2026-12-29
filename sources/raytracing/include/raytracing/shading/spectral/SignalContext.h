#pragma once

#include "conversion.h"
#include "raytracing/common/RGBS.h"
#include "spectrum.h"

#include <vectorization.h>

#include <array>

namespace raytracer::spectral
{
    using namespace vectorization;

    // What takes a spectrum at a context's wavelengths to the signal of the frame's sensor in up to three channels, and
    // that to the image: the observer's X, Y and Z and from there to linear sRGB, or a sensor's channels
    // (SensorResponse) and the colours it shows them in
    struct SignalContext
    {
        // per channel, its weight of each wavelength (the observer's: x-bar, y-bar and z-bar)
        std::array<Float8, 3> weights;

        // per channel, the factor of the weighed sum: a flat spectrum of 1 has the signal 1 (the observer: Y is 1)
        Float4 normalization;

        // from the signal to the image's display-linear RGB
        MFloat4x4 toDisplay;

        // per channel, its part in how bright the image shows the signal (the observer's Y)
        Float4 brightness;

        // The observer's, of the colour matching functions at the context's wavelengths
        [[nodiscard]] static SignalContext ofObserver(const XYZContext& xyz) noexcept;

        [[nodiscard]] Float4 signalOf(const Spectrum& spectrum) const noexcept;

        // What the image shows of the spectrum, display-linear
        [[nodiscard]] RGBS displayOf(const Spectrum& spectrum) const noexcept;

        // How bright the image shows it: the observer's luminance
        [[nodiscard]] Float brightnessOf(const Spectrum& spectrum) const noexcept;
    };
}
