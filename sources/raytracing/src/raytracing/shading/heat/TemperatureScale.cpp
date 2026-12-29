#include "raytracing/shading/heat/TemperatureScale.h"
#include "../../../stdafx.h"

#include "raytracing/shading/heat/HeatContext.h"
#include "raytracing/shading/spectral/SensorResponse.h"
#include "raytracing/shading/spectral/table_lookup.h"

#include <algorithm>

namespace raytracer
{
    namespace
    {
        constexpr ASizeT Entries = 1024;

        [[nodiscard]] Float stepOf(const Float first, const Float last) noexcept
        {
            return (last - first) / static_cast<Float>(Entries - One<ASizeT>());
        }

        // The table's value at the position on its even grid from first to last
        [[nodiscard]] Float8 valueAt(
            const std::vector<Float>& table, const Float8& positions, const Float first, const Float last
        ) noexcept
        {
            const auto entries = (positions - Float8(first)) / Float8(stepOf(first, last));
            return spectral::lookupTable(
                table.data(), spectral::tableCoordinates(entries, Zero<Float>(), One<Float>(), Entries)
            );
        }
    }

    TemperatureScale::TemperatureScale(const spectral::SensorResponse& sensor)
        : logarithms(Entries), reciprocals(Entries)
    {
        // by the wavelengths that every context of a frame has (WavelengthRange::heroAt), so that a pixel's signal of a
        // blackbody reads as its temperature exactly
        const auto& range = sensor.getRange();
        const auto step = stepOf(reciprocal(Most), reciprocal(Least));
        const auto wavelengths = spectral::wavelengthsAt(range.heroAt(Half<Float>()), range);
        const auto heat = HeatContext(wavelengths, HeatSurroundings());
        const auto signal = sensor.signalAt(wavelengths);
        for (auto entry = Zero<ASizeT>(); entry < Entries; ++entry)
        {
            logarithms[entry] = std::log(signal.brightnessOf(
                heat.blackbody(reciprocal(reciprocal(Most) + static_cast<Float>(entry) * step))
            ));
        }

        // the inverse: the signals fall as the reciprocal temperatures grow
        const auto logarithmStep = stepOf(logarithms.front(), logarithms.back());
        auto right = One<ASizeT>();
        for (auto entry = Zero<ASizeT>(); entry < Entries; ++entry)
        {
            const auto logarithm = logarithms.front() + static_cast<Float>(entry) * logarithmStep;
            while (right + One<ASizeT>() < Entries && logarithms[right] > logarithm)
            {
                ++right;
            }
            const auto left = right - One<ASizeT>();
            const auto fraction = (logarithm - logarithms[left]) / (logarithms[right] - logarithms[left]);
            reciprocals[entry] = reciprocal(Most) + (static_cast<Float>(left) + fraction) * step;
        }
    }

    Float8 TemperatureScale::temperatures(const Float8& signals) const noexcept
    {
        const auto positive = max(signals, Float8(std::numeric_limits<Float>::min()));
        return One<Float8>() / valueAt(reciprocals, log(positive), logarithms.front(), logarithms.back());
    }

    Float TemperatureScale::temperature(const Float signal) const noexcept
    {
        return x1(temperatures(Float8(signal)));
    }

    Float TemperatureScale::signal(const Float kelvin) const noexcept
    {
        return std::exp(x1(valueAt(
            logarithms, Float8(reciprocal(max(kelvin, Least))), reciprocal(Most), reciprocal(Least)
        )));
    }
}
