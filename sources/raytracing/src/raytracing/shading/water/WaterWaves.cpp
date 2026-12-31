#include "raytracing/shading/water/WaterWaves.h"
#include "../../../stdafx.h"

#include "raytracing/shading/water/WaveSpectrum.h"

#include <shading/sampling.h>

#include <algorithm>
#include <cmath>
#include <numbers>

namespace raytracer
{
    namespace
    {
        constexpr auto WavesPerOctave = 16;
        // Where the waves begin, per the highest ones' number, and end (per metre): their share of the slopes is below
        // a thousandth beyond both
        constexpr auto First = 0.35;
        constexpr auto Last = 1800.0;

        // A ray as wide as this over the wave's number leaves nothing of it that a Float shows in an image
        constexpr auto Gone = static_cast<Float>(8);
        // and one as narrow as this all
        constexpr auto Whole = static_cast<Float>(0.05);

        // The number (per metre) from which on the water's tension carries the waves more than its weight: those have
        // no sharp crests
        constexpr auto Ripples = 370.0;
        // Up to this many times the highest waves' number the waves carry the water far, and up to this many per metre
        // by as much as shows in the others' places
        constexpr auto Farthest = 6.0;
        // Up to this many times that number they count as large
        constexpr auto Largest = 3.0;
        constexpr auto Swaying = 200.0;

        // Waves shorter than half a metre break without foam: up to this number per metre they take air along
        constexpr auto Foaming = 4.0 * std::numbers::pi;

        // A crest that runs over itself has no slope: as if its water had shrunk to this share of its area
        constexpr auto LeastArea = static_cast<Float>(0.15);

        // An even number in [0, 1) of a wave
        [[nodiscard]] Float_64 evenNumber(const UInt_32 seed, const UInt_32 wave, const UInt_32 use) noexcept
        {
            constexpr auto PerHash = 1.0 / 4294967296.0;
            return PerHash * shading::deriveSeed(shading::deriveSeed(seed, wave), use);
        }

        // The angle to the wind of a wave, within a quarter turn, that a share of them has or less: solves
        // share = 1/2 + angle / pi + along sin(2 angle) / 2 pi. (The spectrum has as many running against the wind,
        // where a picture of the sea can't tell them; in a moving one they would)
        [[nodiscard]] Float_64 angleOf(const Float_64 share, const Float_64 along) noexcept
        {
            auto low = -0.5 * std::numbers::pi;
            auto high = -low;
            constexpr auto Halvings = 30;
            for (auto step = 0; step < Halvings; ++step)
            {
                const auto middle = 0.5 * (low + high);
                const auto below =
                    0.5 + middle * std::numbers::inv_pi + 0.5 * along * std::sin(2.0 * middle) * std::numbers::inv_pi;
                (below < share ? low : high) = middle;
            }
            return 0.5 * (low + high);
        }
    }

    WaterWaves::WaterWaves(const WaveConditions& conditions)
    {
        unitsPerMeter = conditions.unitsPerMeter;
        const auto spectrum = WaveSpectrum(conditions.wind, conditions.fetch);
        const auto first = First * spectrum.peak();
        if (!(first > 0.0 && first < Last))
        {
            return;
        }
        peakLength = static_cast<Float>(
            2.0 * std::numbers::pi / spectrum.peak() * static_cast<Float_64>(conditions.unitsPerMeter)
        );
        const auto octaves = static_cast<int>(std::ceil(std::log2(Last / first)));
        const auto count = static_cast<UInt_32>(octaves * WavesPerOctave);
        blocks.resize(count / Float8::SIZE);
        const auto perUnit = 1.0 / static_cast<Float_64>(conditions.unitsPerMeter);
        // the way the wind blows, against where it comes from
        const auto towards = (static_cast<Float_64>(conditions.direction) + 180.0) * std::numbers::pi / 180.0;
        constexpr auto Turn = 2.0 * std::numbers::pi;
        constexpr auto Step = std::numbers::ln2 / WavesPerOctave;
        for (auto wave = Zero<UInt_32>(); wave < count; ++wave)
        {
            const auto number = first * std::exp(Step * (wave + evenNumber(conditions.seed, wave, 0)));
            // (the golden ratio's multiples are even among any waves in a row, whatever their length)
            const auto place = std::numbers::phi * wave + evenNumber(conditions.seed, count, 1);
            const auto angle = towards + angleOf(place - std::floor(place), spectrum.alongWind(number));
            const auto amplitude = std::sqrt(2.0 * spectrum.heights(number) * number * Step);
            const auto frequency = WaveSpectrum::frequency(number);
            const auto phase = Turn * evenNumber(conditions.seed, wave, 2)
                - std::fmod(frequency * static_cast<Float_64>(conditions.time), Turn);

            auto& block = blocks[wave / Float8::SIZE];
            const auto lane = wave % Float8::SIZE;
            const auto tension = number / Ripples;
            const auto weight = 1.0 / (1.0 + tension * tension);
            block.towardsX[lane] = static_cast<Float>(std::sin(angle));
            block.towardsZ[lane] = static_cast<Float>(-std::cos(angle));
            block.sway[lane] = static_cast<Float>(weight * weight);
            block.number[lane] = static_cast<Float>(number * perUnit);
            block.amplitude[lane] = static_cast<Float>(amplitude * static_cast<Float_64>(conditions.unitsPerMeter));
            block.phase[lane] = static_cast<Float>(phase);
            block.frequency[lane] = static_cast<Float>(frequency);
        }
        for (const auto& block : blocks)
        {
            const auto shortest = static_cast<Float_64>(block.number[0]) / perUnit;
            largest += static_cast<ASizeT>(shortest < Largest * spectrum.peak());
            farthest += static_cast<ASizeT>(shortest < Farthest * spectrum.peak());
            swaying += static_cast<ASizeT>(shortest < Swaying);
            foaming += static_cast<ASizeT>(shortest < Foaming);
            sunk += Half<Float>() * horizontalSum(block.amplitude * block.amplitude * block.number * block.sway);
        }
        // (the heights' deviation five times)
        reach = static_cast<Float>(1.25) * significantHeight() + sunk;
        slopesFrom.resize(blocks.size() + One<ASizeT>());
        for (auto index = blocks.size(); index-- > Zero<ASizeT>();)
        {
            const auto slopes = blocks[index].amplitude * blocks[index].number;
            slopesFrom[index] =
                slopesFrom[index + One<ASizeT>()] + Half<Float>() * horizontalSum(slopes * slopes);
        }
    }

    Float8 WaterWaves::shown(const Block& block, const Float width) noexcept
    {
        // what the mean over a Gaussian leaves that is as wide as a disc of the diameter: a quarter of it is its
        // deviation
        constexpr auto Falloff = static_cast<Float>(-1.0 / 32.0);
        const auto across = block.number * Float8(width);
        return exp(across * across * Float8(Falloff));
    }

    Float4 WaterWaves::swayAt(const Float4& rest, const Float width, const ASizeT count) const noexcept
    {
        const auto x = Float8(vectorization::x(rest));
        const auto z = Float8(vectorization::z(rest));
        auto swayX = Zero<Float8>();
        auto swayZ = Zero<Float8>();
        for (auto index = Zero<ASizeT>(); index < count; ++index)
        {
            const auto& block = blocks[index];
            const auto narrowest = block.number[0] * width;
            if (narrowest > Gone)
            {
                break;
            }
            const auto places = multiplyAdd(block.towardsX, x, block.towardsZ * z);
            auto amplitudes = block.amplitude * block.sway;
            if (narrowest > Whole)
            {
                amplitudes *= shown(block, width);
            }
            const auto sways = amplitudes * cos(multiplyAdd(block.number, places, block.phase));
            swayX = multiplyAdd(sways, block.towardsX, swayX);
            swayZ = multiplyAdd(sways, block.towardsZ, swayZ);
        }
        return Float4(horizontalSum(swayX), Zero<Float>(), horizontalSum(swayZ), Zero<Float>());
    }

    Float4 WaterWaves::restOf(const Float4& point, const Float width) const noexcept
    {
        // The long waves carry the short ones along: first by how much they do, then by all
        auto rest = point;
        constexpr auto Steps = 2;
        for (auto step = 0; step < Steps; ++step)
        {
            rest = point - swayAt(rest, width, farthest);
        }
        return point - swayAt(rest, width, swaying);
    }

    WaterMotion WaterWaves::motionOf(const Float4& rest, const Float width) const noexcept
    {
        return motionBy(rest, width, blocks.size());
    }

    WaterMotion WaterWaves::largeMotionOf(const Float4& rest) const noexcept
    {
        return motionBy(rest, Zero<Float>(), largest);
    }

    Float4 WaterWaves::largeRestOf(const Float4& point) const noexcept
    {
        return point - swayAt(point - swayAt(point, Zero<Float>(), largest), Zero<Float>(), largest);
    }

    Float WaterWaves::largeSlopes() const noexcept
    {
        return blocks.empty() ? Zero<Float>() : slopesFrom[Zero<ASizeT>()] - slopesFrom[largest];
    }

    WaterMotion WaterWaves::motionBy(const Float4& rest, const Float width, const ASizeT count) const noexcept
    {
        const auto x = Float8(vectorization::x(rest));
        const auto z = Float8(vectorization::z(rest));
        auto swayX = Zero<Float8>();
        auto swayZ = Zero<Float8>();
        auto heights = Zero<Float8>();
        auto risesX = Zero<Float8>();
        auto risesZ = Zero<Float8>();
        // how much closer the water has come along x and z, and by how much its squares are skewed
        auto closerX = Zero<Float8>();
        auto closerZ = Zero<Float8>();
        auto skewed = Zero<Float8>();
        for (auto index = Zero<ASizeT>(); index < count; ++index)
        {
            const auto& block = blocks[index];
            // branches: from afar most waves are gone, close by none is, and either needs no exponential
            const auto narrowest = block.number[0] * width;
            if (narrowest > Gone)
            {
                break;
            }
            Float8 sines;
            Float8 cosines;
            const auto places = multiplyAdd(block.towardsX, x, block.towardsZ * z);
            sincos(multiplyAdd(block.number, places, block.phase), sines, cosines);
            auto amplitudes = block.amplitude;
            if (narrowest > Whole)
            {
                amplitudes *= shown(block, width);
            }
            const auto lifts = amplitudes * sines;
            const auto turns = amplitudes * cosines;
            const auto sways = turns * block.sway;
            const auto rises = turns * block.number;
            const auto closer = lifts * block.number * block.sway;
            heights += lifts;
            swayX = multiplyAdd(sways, block.towardsX, swayX);
            swayZ = multiplyAdd(sways, block.towardsZ, swayZ);
            risesX = multiplyAdd(rises, block.towardsX, risesX);
            risesZ = multiplyAdd(rises, block.towardsZ, risesZ);
            const auto closerAlongX = closer * block.towardsX;
            closerX = multiplyAdd(closerAlongX, block.towardsX, closerX);
            skewed = multiplyAdd(closerAlongX, block.towardsZ, skewed);
            closerZ = multiplyAdd(closer * block.towardsZ, block.towardsZ, closerZ);
        }
        const auto alongX = One<Float>() - horizontalSum(closerX);
        const auto alongZ = One<Float>() - horizontalSum(closerZ);
        const auto across = -horizontalSum(skewed);
        const auto riseX = horizontalSum(risesX);
        const auto riseZ = horizontalSum(risesZ);
        WaterMotion motion;
        motion.area = alongX * alongZ - across * across;
        motion.shift = Float4(
            horizontalSum(swayX), horizontalSum(heights) + sunk, horizontalSum(swayZ), Zero<Float>()
        );
        // (the slope over the still water by the inverse of how its places have moved)
        motion.slopes = Float4(
            alongZ * riseX - across * riseZ, Zero<Float>(), alongX * riseZ - across * riseX, Zero<Float>()
        ) / Float4(max(motion.area, LeastArea));
        return motion;
    }

    Float4 WaterWaves::at(const Float4& point, const Float width) const noexcept
    {
        const auto rest = restOf(point, width);
        const auto motion = motionOf(rest, width);
        // the water is beside the point by a little: its slope leads there
        const auto beside = blend<false, true, false, true>(rest + motion.shift - point, Zero<Float4>());
        return motion.slopes + Float4(y(motion.shift) - dot3(motion.slopes, beside)) * OneW<Float4>();
    }

    Float WaterWaves::shownSlopes(const Float width) const noexcept
    {
        if (blocks.empty())
        {
            return Zero<Float>();
        }
        // (two blocks an octave)
        const auto octaves = std::log2(static_cast<Float>(2) / (max(width, std::numeric_limits<Float>::min())
            * blocks[Zero<ASizeT>()].number[0]));
        const auto shown = static_cast<ASizeT>(
            clamp(Two<Float>() * octaves, Zero<Float>(), static_cast<Float>(blocks.size()))
        );
        return slopesFrom[Zero<ASizeT>()] - slopesFrom[shown];
    }

    Float8 WaterWaves::crowdingAt(const Float4& rest, const Float width, const Float8& ago) const noexcept
    {
        const auto x = Float8(vectorization::x(rest));
        const auto z = Float8(vectorization::z(rest));
        auto crowding = Zero<Float8>();
        for (auto index = Zero<ASizeT>(); index < foaming; ++index)
        {
            const auto& block = blocks[index];
            const auto narrowest = block.number[0] * width;
            if (narrowest > Gone)
            {
                break;
            }
            const auto places = multiplyAdd(block.towardsX, x, block.towardsZ * z);
            const auto phases = multiplyAdd(block.number, places, block.phase);
            auto closer = block.amplitude * block.number * block.sway;
            if (narrowest > Whole)
            {
                closer *= shown(block, width);
            }
            // one wave after the other, each at the 8 times
            for (auto lane = Zero<ASizeT>(); lane < Float8::SIZE; ++lane)
            {
                const auto phase = multiplyAdd(Float8(block.frequency[lane]), ago, Float8(phases[lane]));
                crowding = multiplyAdd(Float8(closer[lane]), sin(phase), crowding);
            }
        }
        return crowding;
    }

    Float WaterWaves::hiddenCrowding(const Float width) const noexcept
    {
        auto hidden = Zero<Float8>();
        for (auto index = Zero<ASizeT>(); index < foaming; ++index)
        {
            const auto& block = blocks[index];
            const auto closer = block.amplitude * block.number * block.sway;
            const auto narrowest = block.number[0] * width;
            if (narrowest > Gone)
            {
                hidden = multiplyAdd(closer, closer, hidden);
            }
            else if (narrowest > Whole)
            {
                const auto left = shown(block, width);
                hidden = multiplyAdd(closer * closer, One<Float8>() - left * left, hidden);
            }
        }
        return Half<Float>() * horizontalSum(hidden);
    }

    Float WaterWaves::getUnitsPerMeter() const noexcept
    {
        return unitsPerMeter;
    }

    Float WaterWaves::highest() const noexcept
    {
        return reach;
    }

    Float WaterWaves::highestLength() const noexcept
    {
        return peakLength;
    }

    Float WaterWaves::hiddenSlopes(const Float width) const noexcept
    {
        auto hidden = Zero<Float8>();
        auto index = Zero<ASizeT>();
        for (; index < blocks.size(); ++index)
        {
            const auto& block = blocks[index];
            const auto narrowest = block.number[0] * width;
            if (narrowest > Gone)
            {
                break;
            }
            if (narrowest > Whole)
            {
                const auto left = shown(block, width);
                const auto slopes = block.amplitude * block.number;
                hidden = multiplyAdd(slopes * slopes, One<Float8>() - left * left, hidden);
            }
        }
        return blocks.empty() ? Zero<Float>() : multiplyAdd(Half<Float>(), horizontalSum(hidden), slopesFrom[index]);
    }

    Float WaterWaves::significantHeight() const noexcept
    {
        auto squares = Zero<Float8>();
        for (const auto& block : blocks)
        {
            squares = multiplyAdd(block.amplitude, block.amplitude, squares);
        }
        return static_cast<Float>(4) * vectorization::sqrt(Half<Float>() * horizontalSum(squares));
    }
}
