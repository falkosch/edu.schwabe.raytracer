#include "scenemodel/spectrum_compilation.h"
#include "../stdafx.h"

#include <logging.h>
#include <raytracing/shading/spectral/illuminants.h>
#include <raytracing/shading/spectral/wavelengths.h>

#include <algorithm>
#include <array>
#include <format>
#include <vector>

namespace scenemodel
{
    namespace
    {
        using raytracer::spectral::CumulativeSpectrum;

        // The light's table: every nm over the visible range
        constexpr ASizeT LightCount = 401;
        constexpr ASizeT LightBlocks = (LightCount + 7) / 8;

        // D65 through the table every nm from LAMBDA_MIN on, 8 wavelengths at a time, divided by D65's luminance
        // (per the integral of y-bar, as CumulativeSpectrum::xyz has it) where luminance is given: per that, else as
        // the illuminant's table gives it
        [[nodiscard]] std::vector<Float> daylightThrough(const SpectrumTable* table, const Float luminance)
        {
            const auto steps = Float8(
                Zero<Float>(), One<Float>(), static_cast<Float>(2), static_cast<Float>(3), static_cast<Float>(4),
                static_cast<Float>(5), static_cast<Float>(6), static_cast<Float>(7)
            );
            const auto scale = Float8(luminance > Zero<Float>() ? One<Float>() / luminance : One<Float>());
            std::vector<Float> values(LightBlocks * 8);
            alignas(YMM_ALIGNMENT) std::array<Float, 8> block{};
            for (auto index = Zero<ASizeT>(); index < LightBlocks; ++index)
            {
                const auto wavelengths =
                    Float8(raytracer::spectral::LAMBDA_MIN + static_cast<Float>(8 * index)) + steps;
                const auto light = raytracer::spectral::illuminantAt(raytracer::spectral::Illuminant::D65, wavelengths);
                const auto through = table ? light * max(table->at(wavelengths), Zero<Float8>()) : light;
                store(through * scale, block.data());
                std::ranges::copy(block, values.begin() + static_cast<std::ptrdiff_t>(8 * index));
            }
            values.resize(LightCount);
            return values;
        }

        // D65's luminance as its table gives it
        [[nodiscard]] Float daylightLuminance() noexcept
        {
            static const auto luminance = []
            {
                const auto values = daylightThrough(nullptr, Zero<Float>());
                return y(CumulativeSpectrum::measured(raytracer::spectral::LAMBDA_MIN, One<Float>(), values).xyz());
            }();
            return luminance;
        }
    }

    std::shared_ptr<const CumulativeSpectrum> reflectanceSpectrum(const SpectrumTable& table)
    {
        // once per table and use, not per hit
        if (std::ranges::all_of(table.values, [](const Float value)
            {
                return value >= Zero<Float>() && value <= One<Float>();
            }))
        {
            return std::make_shared<const CumulativeSpectrum>(
                CumulativeSpectrum::measured(table.first, table.step, table.values)
            );
        }
        const auto [least, most] = std::ranges::minmax(table.values);
        logging::scope("Scene").warn([least, most]
        {
            return std::format(
                "A reflectance or transmittance spectrum has values from {:g} to {:g}: kept within 0 and 1", least, most
            );
        });
        auto values = table.values;
        for (auto& value : values)
        {
            value = std::clamp(value, Zero<Float>(), One<Float>());
        }
        return std::make_shared<const CumulativeSpectrum>(CumulativeSpectrum::measured(table.first, table.step, values));
    }

    std::shared_ptr<const CumulativeSpectrum> lightThrough(const SpectrumTable& table)
    {
        return std::make_shared<const CumulativeSpectrum>(CumulativeSpectrum::measured(
            raytracer::spectral::LAMBDA_MIN, One<Float>(), daylightThrough(&table, daylightLuminance())
        ));
    }

    std::shared_ptr<const CumulativeSpectrum> unitLightThrough(const SpectrumTable& table)
    {
        return std::make_shared<const CumulativeSpectrum>(CumulativeSpectrum::ofTable(
            raytracer::spectral::LAMBDA_MIN, One<Float>(), daylightThrough(&table, Zero<Float>())
        ));
    }

    CumulativeSpectrum emissionOf(const SpectrumTable& table) noexcept
    {
        // one value: the same power at every visible wavelength (ofTable would hold it nowhere)
        if (table.values.size() == 1)
        {
            const std::array flat{table.values.front(), table.values.front()};
            return CumulativeSpectrum::ofTable(raytracer::spectral::LAMBDA_MIN, raytracer::spectral::LAMBDA_RANGE, flat);
        }
        return CumulativeSpectrum::ofTable(table.first, table.step, table.values);
    }

    std::shared_ptr<const CumulativeSpectrum> emissionSpectrum(const SpectrumTable& table)
    {
        return std::make_shared<const CumulativeSpectrum>(emissionOf(table));
    }
}
