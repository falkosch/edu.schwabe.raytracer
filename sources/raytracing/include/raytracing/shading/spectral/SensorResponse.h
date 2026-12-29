#pragma once

#include "CumulativeSpectrum.h"
#include "SignalContext.h"
#include "WavelengthRange.h"

#include <vectorization.h>

#include <array>
#include <memory>
#include <vector>

namespace raytracer
{
    class TemperatureScale;
}

namespace raytracer::spectral
{
    using namespace vectorization;

    // A sensor that takes the observer's place in a render: the wavelengths it sees, the response of each of its one to
    // three channels per radiant power, and the colours the image shows them in. A channel's signal is the spectrum's
    // mean weighed by its response, so that a flat spectrum of 1 has the signal 1 in every channel, as it has luminance
    // 1 to the observer
    class SensorResponse
    {
    public:
        // The responses of the channels (1 to 3, any scale) every step nm from first on, linear between them and 0
        // beyond; each channel's colour in the image (display-linear RGB) by the columns of toDisplay. A channel must
        // reach over a step of the range at least, so that each context sees something of it
        SensorResponse(
            const WavelengthRange& range, Float first, Float step, std::vector<std::vector<Float>> channels,
            const MFloat4x4& toDisplay
        );

        // Of one channel, which the image shows as a grey
        SensorResponse(const WavelengthRange& range, Float first, Float step, std::vector<Float> channel);

        [[nodiscard]] const WavelengthRange& getRange() const noexcept;

        [[nodiscard]] ASizeT getChannelCount() const noexcept;

        // A thermal camera's calibration (WavelengthRange::isThermal); null for the others
        [[nodiscard]] const TemperatureScale* getTemperatures() const noexcept;

        // The channels' responses at the wavelengths; 0 for a channel there isn't
        [[nodiscard]] std::array<Float8, 3> responsesAt(const Float8& wavelengths) const noexcept;

        // What takes a spectrum at the wavelengths (a step of the range apart) to the image
        [[nodiscard]] SignalContext signalAt(const Float8& wavelengths) const noexcept;

        // That of spectra in 8 bins, a step of the range each (SpectralImage), as makeBinnedXYZContext's
        [[nodiscard]] SignalContext binnedSignal() const noexcept;

        // How much each wavelength counts in the image: the largest of the channels' responses there, each per its peak
        [[nodiscard]] Float8 visibilityAt(const Float8& wavelengths) const noexcept;

        // How bright the image shows a light of the spectrum, in steps of a 50th of a step of the range: what a
        // spectrum's luminance is to the observer
        [[nodiscard]] Float brightnessOf(const CumulativeSpectrum& spectrum) const noexcept;

        // That of white light of luminance 1 (D65, SpectralContext::fromRGB)
        [[nodiscard]] Float whiteBrightness() const noexcept;

    private:
        WavelengthRange range;
        Float first;
        Float step;
        // (a table of two values at least)
        std::vector<std::vector<Float>> channels;
        Float4 peaks;
        MFloat4x4 toDisplay;
        Float4 brightness;
        Float white;
        // (shared by copies)
        std::shared_ptr<const TemperatureScale> temperatures;

        [[nodiscard]] SignalContext signalOf(const std::array<Float8, 3>& weights) const noexcept;

        // The mean of brightnessOf over the contexts of the range, for spectrumAt(wavelengths)
        template <typename SpectrumAt>
        [[nodiscard]] Float meanBrightness(const SpectrumAt& spectrumAt) const noexcept;
    };
}
