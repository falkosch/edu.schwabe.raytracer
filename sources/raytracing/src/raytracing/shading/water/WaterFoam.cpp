#include "raytracing/shading/water/WaterFoam.h"
#include "../../../stdafx.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <limits>
#include <numbers>
#include <vector>

namespace raytracer
{
    namespace
    {
        // When the water of a place may have broken (s ago), and how much of its foam is left of each: it decays to 1/e
        // in 3.5 s (Monahan et al. 1986)
        constexpr auto Decay = 3.53;
        constexpr std::array<double, Float8::SIZE> Ago{0.0, 0.15, 0.35, 0.65, 1.1, 1.8, 2.9, 4.5};

        // How sharp the edge is of where it breaks, in shares of the area: a wave's crest breaks by and by
        constexpr auto Edge = static_cast<Float>(0.06);

        // The lace: the size of its largest holes (m), and the width of its threads' edges per the foam's amount
        constexpr auto LaceSize = 0.7;
        constexpr ASizeT LaceOctaves = 5;
        constexpr auto LaceGain = 0.62;
        constexpr auto ThreadEdge = static_cast<Float>(0.3);

        // The shares of its places for which its height is known: thin foam lies on the highest of its ridges
        constexpr std::array<double, 16> Shares{
            0.002, 0.005, 0.01, 0.02, 0.04, 0.07, 0.11, 0.16, 0.22, 0.3, 0.4, 0.5, 0.6, 0.7, 0.8, 0.9
        };

        [[nodiscard]] Float8 agoLanes() noexcept
        {
            Float8 lanes;
            for (auto lane = Zero<ASizeT>(); lane < Float8::SIZE; ++lane)
            {
                lanes[lane] = static_cast<Float>(Ago[lane]);
            }
            return lanes;
        }

        [[nodiscard]] Float8 leftLanes() noexcept
        {
            Float8 lanes;
            for (auto lane = Zero<ASizeT>(); lane < Float8::SIZE; ++lane)
            {
                lanes[lane] = static_cast<Float>(std::exp(-Ago[lane] / Decay));
            }
            return lanes;
        }

        // The share of a normal distribution below a number of its deviations, by a logistic function that fits it to
        // 1.4e-4 (Bowling et al. 2009, "A logistic approximation to the cumulative normal distribution")
        [[nodiscard]] Float8 shareBelow(const Float8& deviations) noexcept
        {
            constexpr auto Cubic = static_cast<Float>(-0.07056);
            constexpr auto Linear = static_cast<Float>(-1.5976);
            constexpr auto Reach = static_cast<Float>(8);
            const auto x = clamp(deviations, Float8(-Reach), Float8(Reach));
            return One<Float8>()
                / (One<Float8>() + exp(x * multiplyAdd(x * x, Float8(Cubic), Float8(Linear))));
        }

        // The number of deviations below which a share of a normal distribution lies
        [[nodiscard]] double deviationsOf(const double share) noexcept
        {
            auto low = -12.0;
            auto high = 12.0;
            for (auto step = 0; step < 60; ++step)
            {
                const auto middle = 0.5 * (low + high);
                (0.5 * std::erfc(-middle / std::numbers::sqrt2) < share ? low : high) = middle;
            }
            return 0.5 * (low + high);
        }
    }

    Float_64 WaterFoam::coverageUnder(const Float_64 wind) noexcept
    {
        // Callaghan et al. 2008, "Relationship of oceanic whitecap coverage to wind speed and wind speed history": two
        // cubes, in percent
        const auto cube = [](const Float_64 value) { return value * value * value; };
        constexpr auto Least = 3.70;
        constexpr auto Crossing = 10.18;
        const auto percent = wind <= Least ? 0.0
            : wind < Crossing              ? 3.18e-3 * cube(wind - Least)
                                           : 4.82e-4 * cube(wind + 1.98);
        return std::min(0.01 * percent, 0.5);
    }

    WaterFoam::WaterFoam(std::shared_ptr<const WaterWaves> wavesIn, const Float wind)
        : waves(std::move(wavesIn)),
          lace(0x0f0a3u, LaceOctaves, static_cast<Float>(LaceGain), NoiseShape::Ridged),
          lacePerUnit(static_cast<Float>(1.0 / LaceSize) / waves->getUnitsPerMeter()),
          spread(vectorization::sqrt(waves->hiddenCrowding(std::numeric_limits<Float>::max()) + sqr(Edge)))
    {
        const auto covered = coverageUnder(static_cast<Float_64>(wind));
        if (!(covered > 0.0) || !(spread > Edge))
        {
            return;
        }
        std::vector<Float> heights(8192);
        for (auto place = Zero<ASizeT>(); place < heights.size(); ++place)
        {
            const auto along = 0.173 * static_cast<double>(place);
            const auto across = 0.291 * static_cast<double>(place % 1021);
            heights[place] = w(lace.at(
                Float4(static_cast<Float>(along), Zero<Float>(), static_cast<Float>(across), Zero<Float>())
            ));
        }
        std::ranges::sort(heights, std::greater());
        for (auto index = Zero<ASizeT>(); index < ridges.size(); ++index)
        {
            ridges[index] = heights[static_cast<ASizeT>(Shares[index] * static_cast<double>(heights.size()))];
        }

        // How much foam trails behind what breaks: by places all over the sea, with a threshold that enough of them
        // pass
        constexpr auto Places = 2048;
        constexpr auto Often = 0.03;
        const auto deviation = static_cast<double>(spread);
        breaking = static_cast<Float>(-deviationsOf(Often) * deviation);
        const auto apart = static_cast<double>(waves->highestLength()) * 0.37;
        auto sum = Zero<Float>();
        for (auto place = 0; place < Places; ++place)
        {
            const auto along = apart * place;
            const auto across = apart * 61.0 * (std::numbers::phi * place - std::floor(std::numbers::phi * place));
            sum += amountAt(
                Float4(static_cast<Float>(along), Zero<Float>(), static_cast<Float>(across), One<Float>()),
                Zero<Float>()
            );
        }
        trailing = max(sum / static_cast<Float>(Places * Often), Half<Float>());
        breaking = static_cast<Float>(
            -deviationsOf(std::min(covered / static_cast<double>(trailing), 0.5)) * deviation
        );
        present = true;
    }

    bool WaterFoam::any() const noexcept
    {
        return present;
    }

    Float WaterFoam::amountAt(const Float4& rest, const Float width) const noexcept
    {
        static const auto ago = agoLanes();
        static const auto left = leftLanes();
        const auto hidden = waves->hiddenCrowding(width);
        const auto edge = vectorization::sqrt(hidden + sqr(Edge));
        const auto amounts = shareBelow((waves->crowdingAt(rest, width, ago) - Float8(breaking)) / Float8(edge)) * left;
        // (where the crests aren't seen, what trails behind them isn't in there)
        const auto unseen = hidden / (sqr(spread) - sqr(Edge));
        return min(x1(maxv(amounts)) * (One<Float>() + (trailing - One<Float>()) * unseen), One<Float>());
    }

    Float WaterFoam::higherThan(const Float noise) const noexcept
    {
        if (noise >= ridges.front())
        {
            return Zero<Float>();
        }
        for (auto index = One<ASizeT>(); index < ridges.size(); ++index)
        {
            if (noise >= ridges[index])
            {
                const auto from = static_cast<Float>(Shares[index - One<ASizeT>()]);
                const auto to = static_cast<Float>(Shares[index]);
                const auto part = (ridges[index - One<ASizeT>()] - noise)
                    / max(ridges[index - One<ASizeT>()] - ridges[index], std::numeric_limits<Float>::min());
                return from + (to - from) * part;
            }
        }
        return One<Float>();
    }

    Float WaterFoam::coverageAt(const Float4& point, const Float width) const noexcept
    {
        if (!present)
        {
            return Zero<Float>();
        }
        const auto rest = waves->restOf(point, width);
        const auto amount = amountAt(rest, width);
        // a branch: most of the sea has none, and the lace costs as much again
        if (!(amount > static_cast<Float>(1e-3)))
        {
            return Zero<Float>();
        }
        const auto wide = width * lacePerUnit;
        const auto place = zeroW(rest - OneY<Float4>() * Float4(y(rest))) * Float4(lacePerUnit);
        // the noise as an even number from 0 to 1, less even the more of it a ray is too wide to see
        const auto blurred = clamp(wide / OctaveNoise::VanishingWidth, Zero<Float>(), One<Float>());
        if (!(blurred < One<Float>()))
        {
            return amount;
        }
        // the noise as an even number from 0 to 1, so that the foam's threads cover as much as there is of it
        const auto even = higherThan(w(lace.at(place, wide)));
        const auto covered = clamp(
            (One<Float>() + ThreadEdge - even / amount) / (Two<Float>() * ThreadEdge), Zero<Float>(), One<Float>()
        );
        return covered + (amount - covered) * blurred;
    }
}
