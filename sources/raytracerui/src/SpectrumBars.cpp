#include "SpectrumBars.h"
#include "stdafx.h"

#include <algorithm>
#include <cmath>

namespace raytracerui
{
    namespace
    {
        constexpr auto Min = static_cast<float>(raytracer::spectral::LAMBDA_MIN);
        constexpr auto Max = static_cast<float>(raytracer::spectral::LAMBDA_MAX);
    }

    SpectrumBars::SpectrumBars(const scenemodel::SpectrumTable& table, const float left, const float width) noexcept
        : first(static_cast<float>(table.first)), step(static_cast<float>(table.step)), count(table.values.size()),
          left(left), width(width)
    {
    }

    std::pair<ASizeT, ASizeT> SpectrumBars::range() const noexcept
    {
        // one value or none (or no step: SpectrumTable::at takes the first value everywhere)
        if (count < Two<ASizeT>() || !(step > 0.f))
        {
            return {Zero<ASizeT>(), std::min(count, One<ASizeT>())};
        }
        // a table that ends before the range or begins after it has its end's bar
        return {nearest(Min), nearest(Max) + One<ASizeT>()};
    }

    ASizeT SpectrumBars::at(const float screenX) const noexcept
    {
        const auto [begin, end] = range();
        if (end - begin < Two<ASizeT>())
        {
            return begin;
        }
        return std::clamp(nearest(Min + (screenX - left) / width * (Max - Min)), begin, end - One<ASizeT>());
    }

    std::pair<float, float> SpectrumBars::edges(const ASizeT index) const noexcept
    {
        const auto [begin, end] = range();
        if (end - begin < Two<ASizeT>())
        {
            return {left, left + width};
        }
        // the values are held beyond the table: its first and last bars reach to the range's ends
        const auto middle = wavelengthOf(index);
        return {screenX(index == begin ? Min : std::max(middle - 0.5f * step, Min)),
                screenX(index + One<ASizeT>() == end ? Max : std::min(middle + 0.5f * step, Max))};
    }

    float SpectrumBars::wavelengthOf(const ASizeT index) const noexcept
    {
        return first + static_cast<float>(index) * step;
    }

    ASizeT SpectrumBars::nearest(const float wavelength) const noexcept
    {
        const auto index = std::round((wavelength - first) / step);
        return static_cast<ASizeT>(std::clamp(index, 0.f, static_cast<float>(count - One<ASizeT>())));
    }

    float SpectrumBars::screenX(const float wavelength) const noexcept
    {
        return left + (wavelength - Min) / (Max - Min) * width;
    }
}
