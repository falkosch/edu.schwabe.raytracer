#include "raytracing/shading/spectral/SensorResponse.h"
#include "../../../stdafx.h"

#include "raytracing/shading/color/rgb_luminance.h"
#include "raytracing/shading/heat/TemperatureScale.h"
#include "raytracing/shading/spectral/RGBUpsampling.h"
#include "raytracing/shading/spectral/table_lookup.h"

#include <algorithm>
#include <cassert>

namespace raytracer::spectral
{
    namespace
    {
        constexpr ASizeT Channels = 3;

        // The contexts of a range that a mean over it takes
        constexpr ASizeT Steps = 50;

        // One channel as a grey
        [[nodiscard]] MFloat4x4 greyDisplay() noexcept
        {
            // (its rows)
            return MFloat4x4(OneX<Float4>(), OneX<Float4>(), OneX<Float4>(), Zero<Float4>());
        }

        // 1 per each channel's sum over the wavelengths, 0 for one without a response
        [[nodiscard]] Float4 reciprocalSums(const std::array<Float8, Channels>& weights) noexcept
        {
            const auto sums = weighedSums(Spectrum{One<Float8>()}, weights[0], weights[1], weights[2]);
            const auto responds = sums > Zero<Float4>();
            return select(responds, One<Float4>() / select(responds, sums, One<Float4>()), Zero<Float4>());
        }
    }

    SensorResponse::SensorResponse(
        const WavelengthRange& rangeIn, const Float firstIn, const Float stepIn,
        std::vector<std::vector<Float>> channelsIn, const MFloat4x4& toDisplayIn
    )
        : range(rangeIn), first(firstIn), step(stepIn), channels(std::move(channelsIn)), peaks(Zero<Float4>()),
          toDisplay(toDisplayIn), brightness(Zero<Float4>()), white(Zero<Float>())
    {
        assert(!channels.empty() && channels.size() <= Channels);
        for (auto channel = Zero<ASizeT>(); channel < channels.size(); ++channel)
        {
            assert(channels[channel].size() > One<ASizeT>());
            peaks[channel] = std::ranges::max(channels[channel]);
        }
        // (the matrix's columns)
        brightness = Float4(
            color::rgbLuminance(toDisplay * OneX<Float4>()), color::rgbLuminance(toDisplay * OneY<Float4>()),
            color::rgbLuminance(toDisplay * OneZ<Float4>()), Zero<Float>()
        );
        white = meanBrightness([](const Float8& wavelengths) { return upsamplingAt(wavelengths).illuminant; });
        if (range.isThermal())
        {
            temperatures = std::make_shared<const TemperatureScale>(*this);
        }
    }

    SensorResponse::SensorResponse(
        const WavelengthRange& rangeIn, const Float firstIn, const Float stepIn, std::vector<Float> channel
    )
        : SensorResponse(rangeIn, firstIn, stepIn, std::vector<std::vector<Float>>{std::move(channel)}, greyDisplay())
    {
    }

    const WavelengthRange& SensorResponse::getRange() const noexcept
    {
        return range;
    }

    ASizeT SensorResponse::getChannelCount() const noexcept
    {
        return channels.size();
    }

    const TemperatureScale* SensorResponse::getTemperatures() const noexcept
    {
        return temperatures.get();
    }

    std::array<Float8, 3> SensorResponse::responsesAt(const Float8& wavelengths) const noexcept
    {
        std::array responses{Zero<Float8>(), Zero<Float8>(), Zero<Float8>()};
        for (auto channel = Zero<ASizeT>(); channel < channels.size(); ++channel)
        {
            const auto& table = channels[channel];
            const auto last = first + step * static_cast<Float>(table.size() - One<ASizeT>());
            const auto inside = (wavelengths >= Float8(first)) & (wavelengths <= Float8(last));
            responses[channel] = select(
                inside, lookupTable(table.data(), tableCoordinates(wavelengths, first, step, table.size())),
                Zero<Float8>()
            );
        }
        return responses;
    }

    SignalContext SensorResponse::signalOf(const std::array<Float8, 3>& weights) const noexcept
    {
        return SignalContext{weights, reciprocalSums(weights), toDisplay, brightness};
    }

    SignalContext SensorResponse::signalAt(const Float8& wavelengths) const noexcept
    {
        return signalOf(responsesAt(wavelengths));
    }

    SignalContext SensorResponse::binnedSignal() const noexcept
    {
        std::array bins{Zero<Float8>(), Zero<Float8>(), Zero<Float8>()};
        for (auto index = Zero<ASizeT>(); index < Steps; ++index)
        {
            const auto shift = (static_cast<Float>(index) + Half<Float>()) / static_cast<Float>(Steps);
            const auto responses = responsesAt(wavelengthsAt(range.first + shift * range.step(), range));
            for (auto channel = Zero<ASizeT>(); channel < Channels; ++channel)
            {
                bins[channel] += responses[channel];
            }
        }
        return signalOf(bins);
    }

    Float8 SensorResponse::visibilityAt(const Float8& wavelengths) const noexcept
    {
        const auto responses = responsesAt(wavelengths);
        auto visibility = Zero<Float8>();
        for (auto channel = Zero<ASizeT>(); channel < channels.size(); ++channel)
        {
            if (peaks[channel] > Zero<Float>())
            {
                visibility = max(visibility, responses[channel] / Float8(peaks[channel]));
            }
        }
        return visibility;
    }

    template <typename SpectrumAt>
    Float SensorResponse::meanBrightness(const SpectrumAt& spectrumAt) const noexcept
    {
        auto sums = Zero<Float4>();
        auto responses = Zero<Float4>();
        for (auto index = Zero<ASizeT>(); index < Steps; ++index)
        {
            const auto shift = (static_cast<Float>(index) + Half<Float>()) / static_cast<Float>(Steps);
            const auto wavelengths = wavelengthsAt(range.first + shift * range.step(), range);
            const auto weights = responsesAt(wavelengths);
            sums += weighedSums(Spectrum{spectrumAt(wavelengths)}, weights[0], weights[1], weights[2]);
            responses += weighedSums(Spectrum{One<Float8>()}, weights[0], weights[1], weights[2]);
        }
        const auto responds = responses > Zero<Float4>();
        const auto signal = select(responds, sums / select(responds, responses, One<Float4>()), Zero<Float4>());
        return dot3(signal, brightness);
    }

    Float SensorResponse::brightnessOf(const CumulativeSpectrum& spectrum) const noexcept
    {
        const auto halfWidth = Two<Float>() * range.step() / static_cast<Float>(Steps);
        return meanBrightness(
            [&](const Float8& wavelengths) { return spectrum.meanAt(wavelengths, halfWidth, range); }
        );
    }

    Float SensorResponse::whiteBrightness() const noexcept
    {
        return white;
    }
}
