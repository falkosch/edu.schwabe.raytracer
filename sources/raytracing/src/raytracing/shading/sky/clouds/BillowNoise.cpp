#include "raytracing/shading/sky/clouds/BillowNoise.h"
#include "../../../../stdafx.h"

#include "raytracing/common/float_array.h"
#include "raytracing/common/lane_random.h"
#include "raytracing/shading/fog/noise_cube.h"

#include <shading/sampling.h>

#include <cmath>

namespace raytracer::sky
{
    namespace
    {
        // The octaves, each at twice the frequency of the one before and Gain of its weight
        constexpr ASizeT Octaves = 3;
        constexpr auto Gain = static_cast<Float>(0.45);
        // the deviations of the noise that reach the ends of its range
        constexpr auto Deviations = static_cast<Float>(2);

        // The squared distances of a row's texels to the nearest of the points that a lattice of cells a side holds,
        // one per cell, in cells; y and z: the row's place in cells
        void addRow(
            Float8* const row, const UInt_32 seed, const ASizeT cells, const Float y, const Float z, const Float weight
        ) noexcept
        {
            constexpr auto Blocks = BillowNoise::Resolution / Float8::SIZE;
            alignas(YMM_ALIGNMENT) constexpr auto Lanes = floatArray({0, 1, 2, 3, 4, 5, 6, 7});
            const auto perTexel = static_cast<Float>(cells) / static_cast<Float>(BillowNoise::Resolution);
            const auto count = static_cast<UInt_32>(cells);
            const auto cellY = static_cast<UInt_32>(y);
            const auto cellZ = static_cast<UInt_32>(z);
            const auto counts = UInt8_32(count);
            for (auto block = Zero<ASizeT>(); block < Blocks; ++block)
            {
                const auto first = Float8(static_cast<Float>(block * Float8::SIZE));
                const auto x = (first + Float8(Lanes.data()) + Half<Float8>()) * Float8(perTexel);
                const auto cellX = floor(x);
                auto nearest = Float8(static_cast<Float>(8));
                // (cells beyond an edge are those at the other: one more round of cells keeps the numbers above 0)
                for (auto neighbour = Zero<UInt_32>(); neighbour < 27u; ++neighbour)
                {
                    const auto stepX = static_cast<Float>(neighbour % 3u) - One<Float>();
                    const auto stepY = static_cast<Float>(neighbour / 3u % 3u) - One<Float>();
                    const auto stepZ = static_cast<Float>(neighbour / 9u) - One<Float>();
                    const auto numberY = (cellY + count + neighbour / 3u % 3u - One<UInt_32>()) % count;
                    const auto numberZ = (cellZ + count + neighbour / 9u - One<UInt_32>()) % count;
                    const auto placeX = cellX + Float8(stepX);
                    // the cell's number along x, from 0 to the count
                    const auto wrapped = placeX
                        - floor(placeX * Float8(One<Float>() / static_cast<Float>(cells)))
                            * Float8(static_cast<Float>(cells));
                    const auto numbers =
                        (UInt8_32(numberZ) * counts + UInt8_32(numberY)) * counts + convert<UInt8_32>(wrapped);
                    const auto seeds = shading::deriveSeeds(UInt8_32(seed), numbers);
                    const auto offsetX = placeX + laneRandom(seeds, Zero<UInt_32>()) - x;
                    const auto offsetY =
                        Float8(static_cast<Float>(cellY) + stepY - y) + laneRandom(seeds, One<UInt_32>());
                    const auto offsetZ =
                        Float8(static_cast<Float>(cellZ) + stepZ - z) + laneRandom(seeds, 2u);
                    nearest = min(nearest, offsetX * offsetX + offsetY * offsetY + offsetZ * offsetZ);
                }
                row[block] -= nearest * Float8(weight);
            }
        }
    }

    BillowNoise::BillowNoise(const UInt_32 seed)
        : texels(Resolution * Resolution * Resolution / Float8::SIZE, Zero<Float8>())
    {
        constexpr auto RowBlocks = Resolution / Float8::SIZE;
#pragma omp parallel for schedule(static)
        for (auto plane = 0; plane < static_cast<int>(Resolution); ++plane)
        {
            for (auto line = Zero<ASizeT>(); line < Resolution; ++line)
            {
                auto* const row = &texels[(static_cast<ASizeT>(plane) * Resolution + line) * RowBlocks];
                auto cells = Period;
                auto weight = One<Float>();
                for (auto octave = Zero<UInt_32>(); octave < Octaves; ++octave)
                {
                    const auto perTexel = static_cast<Float>(cells) / static_cast<Float>(Resolution);
                    addRow(
                        row, shading::deriveSeed(seed, octave), cells,
                        (static_cast<Float>(line) + Half<Float>()) * perTexel,
                        (static_cast<Float>(plane) + Half<Float>()) * perTexel, weight
                    );
                    cells *= 2;
                    weight *= Gain;
                }
            }
        }

        // 0 on average, Deviations of them the whole range
        auto sum = 0.0;
        auto squares = 0.0;
        for (const auto& block : texels)
        {
            for (auto lane = Zero<ASizeT>(); lane < Float8::SIZE; ++lane)
            {
                const auto texel = static_cast<double>(block[lane]);
                sum += texel;
                squares += texel * texel;
            }
        }
        const auto count = static_cast<double>(texels.size() * Float8::SIZE);
        const auto mean = sum / count;
        const auto scale = 1.0 / (static_cast<double>(Deviations) * std::sqrt(squares / count - mean * mean));
        for (auto& block : texels)
        {
            block = clamp(
                (block - Float8(static_cast<Float>(mean))) * Float8(static_cast<Float>(scale)), NegativeOne<Float8>(),
                One<Float8>()
            );
        }
    }

    Float8 BillowNoise::at(const Float3x8& points) const noexcept
    {
        constexpr auto PerBillow = static_cast<Float>(Resolution / Period);
        return lookUpNoiseCube<Resolution>(&texels.front()[Zero<ASizeT>()], askew(points, PerBillow));
    }
}
