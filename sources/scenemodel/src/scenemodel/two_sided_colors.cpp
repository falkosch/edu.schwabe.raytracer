#include "scenemodel/two_sided_colors.h"
#include "../stdafx.h"

#include "scenemodel/color_conversion.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace scenemodel
{
    namespace
    {
        [[nodiscard]] bool isMeasured(const Color& color) noexcept
        {
            return color.space == ColorSpace::Spectrum && color.spectrum;
        }

        [[nodiscard]] std::shared_ptr<const SpectrumTable> tableOf(const Color& color)
        {
            return isMeasured(color) ? color.spectrum : reflectanceSpectrumOf(color);
        }

        [[nodiscard]] Float lastOf(const SpectrumTable& table) noexcept
        {
            return table.values.empty()
                       ? table.first
                       : table.first + table.step * static_cast<Float>(table.values.size() - One<ASizeT>());
        }
    }

    TwoSidedColors twoSidedColors(const Color& reflected, const Color& transmitted)
    {
        if (!isMeasured(reflected) && !isMeasured(transmitted))
        {
            const auto front = min(max(toLinearSRGB(reflected), Zero<Float3>()), One<Float3>());
            const auto behind = min(max(toLinearSRGB(transmitted), Zero<Float3>()), One<Float3>());
            const auto sum = front + behind;
            return {
                Color{ColorSpace::LinearSRGB, min(sum, One<Float3>())},
                Color{ColorSpace::LinearSRGB, behind / max(sum, Float3(Epsilon<Float>()))}, nullptr, max(sum)
            };
        }
        const auto front = tableOf(reflected);
        const auto behind = tableOf(transmitted);
        const auto first = std::min(front->first, behind->first);
        const auto count =
            static_cast<ASizeT>(std::lround(std::max(lastOf(*front), lastOf(*behind)) - first)) + One<ASizeT>();
        const auto steps = Float8(
            Zero<Float>(), One<Float>(), static_cast<Float>(2), static_cast<Float>(3), static_cast<Float>(4),
            static_cast<Float>(5), static_cast<Float>(6), static_cast<Float>(7)
        );
        auto diffusion = SpectrumTable{{}, first, One<Float>(), {}};
        auto translucency = SpectrumTable{{}, first, One<Float>(), {}};
        auto passed = SpectrumTable{{}, first, One<Float>(), {}};
        const auto padded = (count + 7) / 8 * 8;
        diffusion.values.resize(padded);
        translucency.values.resize(padded);
        passed.values.resize(padded);
        auto most = Zero<Float8>();
        alignas(YMM_ALIGNMENT) std::array<Float, 8> block{};
        for (auto at = Zero<ASizeT>(); at < count; at += 8)
        {
            const auto wavelengths = Float8(first + static_cast<Float>(at)) + steps;
            const auto back = min(max(front->at(wavelengths), Zero<Float8>()), One<Float8>());
            const auto through = min(max(behind->at(wavelengths), Zero<Float8>()), One<Float8>());
            const auto sum = back + through;
            // (the lanes beyond the last value hold it: no more than the tables have)
            most = max(most, sum);
            store(min(sum, One<Float8>()), block.data());
            std::ranges::copy(block, diffusion.values.begin() + static_cast<std::ptrdiff_t>(at));
            store(through / max(sum, Epsilon<Float8>()), block.data());
            std::ranges::copy(block, translucency.values.begin() + static_cast<std::ptrdiff_t>(at));
            store(through, block.data());
            std::ranges::copy(block, passed.values.begin() + static_cast<std::ptrdiff_t>(at));
        }
        diffusion.values.resize(count);
        translucency.values.resize(count);
        passed.values.resize(count);
        alignas(YMM_ALIGNMENT) std::array<Float, 8> mosts{};
        store(most, mosts.data());
        return {
            Color::ofSpectrum(std::make_shared<const SpectrumTable>(std::move(diffusion))),
            Color::ofSpectrum(std::make_shared<const SpectrumTable>(std::move(translucency))),
            std::make_shared<const SpectrumTable>(std::move(passed)),
            std::ranges::max(mosts)
        };
    }
}
