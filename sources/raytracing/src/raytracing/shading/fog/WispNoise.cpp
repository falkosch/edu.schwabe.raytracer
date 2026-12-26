#include "raytracing/shading/fog/WispNoise.h"
#include "../../../stdafx.h"

#include <shading/sampling.h>

#include <array>
#include <bit>
#include <cmath>

namespace raytracer
{
    namespace
    {
        // The octaves, each at twice the frequency of the one before and Gain of its weight
        constexpr ASizeT Octaves = 3;
        constexpr auto Gain = static_cast<Float>(0.6);
        // the deviations of the noise that reach the ends of its range
        constexpr auto Deviations = static_cast<Float>(2);

        // values in blocks of 8
        using Texels = std::vector<Float8, AlignedAllocator<Float8>>;

        // The weights of the four lattice values around a place within a cell
        [[nodiscard]] std::array<Float, 4> splineWeights(const Float within) noexcept
        {
            const auto rest = One<Float>() - within;
            const auto sixth = static_cast<Float>(1.0 / 6.0);
            const auto squared = within * within;
            const auto cubed = squared * within;
            return {
                rest * rest * rest * sixth,
                (static_cast<Float>(3) * cubed - static_cast<Float>(6) * squared + static_cast<Float>(4)) * sixth,
                (static_cast<Float>(-3) * cubed + static_cast<Float>(3) * squared + static_cast<Float>(3) * within
                 + One<Float>()) * sixth,
                cubed * sixth
            };
        }

        // The planes of a periodic lattice, planeBlocks blocks each, as Resolution planes between them: the first axis
        // of a B-spline's three
        [[nodiscard]] Texels refined(const Texels& lattice, const ASizeT planes, const ASizeT planeBlocks)
        {
            constexpr auto Resolution = WispNoise::Resolution;
            Texels result(Resolution * planeBlocks);
            const auto perTexel = static_cast<Float>(planes) / static_cast<Float>(Resolution);
            for (auto texel = Zero<ASizeT>(); texel < Resolution; ++texel)
            {
                const auto place = static_cast<Float>(texel) * perTexel;
                const auto cell = static_cast<ASizeT>(place);
                const auto weights = splineWeights(place - static_cast<Float>(cell));
                for (auto block = Zero<ASizeT>(); block < planeBlocks; ++block)
                {
                    auto sum = Zero<Float8>();
                    for (auto point = Zero<ASizeT>(); point < weights.size(); ++point)
                    {
                        const auto plane = (cell + planes + point - One<ASizeT>()) % planes;
                        sum += lattice[plane * planeBlocks + block] * Float8(weights[point]);
                    }
                    result[texel * planeBlocks + block] = sum;
                }
            }
            return result;
        }

        // The values of planes of rows as rows of planes: the last axis first
        [[nodiscard]] Texels turned(const Texels& values, const ASizeT rowSize)
        {
            Texels result(values.size());
            const auto rows = values.size() * Float8::SIZE / rowSize;
            for (auto row = Zero<ASizeT>(); row < rows; ++row)
            {
                for (auto column = Zero<ASizeT>(); column < rowSize; ++column)
                {
                    const auto from = row * rowSize + column;
                    const auto to = column * rows + row;
                    result[to / Float8::SIZE][to % Float8::SIZE] = values[from / Float8::SIZE][from % Float8::SIZE];
                }
            }
            return result;
        }
    }

    WispNoise::WispNoise(const UInt_32 seed)
        : texels(Resolution * Resolution * Resolution / Float8::SIZE)
    {
        auto weight = One<Float>();
        auto lattice = Period;
        for (auto octave = Zero<ASizeT>(); octave < Octaves; ++octave)
        {
            // random values from -1 to 1 on the octave's lattice
            Texels values(lattice * lattice * lattice / Float8::SIZE);
            const auto octaveSeed = deriveSeed(seed, static_cast<UInt_32>(octave));
            for (auto index = Zero<ASizeT>(); index < values.size() * Float8::SIZE; ++index)
            {
                const auto random = deriveSeed(octaveSeed, static_cast<UInt_32>(index));
                values[index / Float8::SIZE][index % Float8::SIZE] =
                    static_cast<Float>(random) * static_cast<Float>(1.0 / 2147483648.0) - One<Float>();
            }
            // refined along each axis, which the turn then puts last: three turns bring them back in order
            for (auto axis = Zero<ASizeT>(); axis < 3; ++axis)
            {
                values = refined(values, lattice, values.size() / lattice);
                values = turned(values, values.size() * Float8::SIZE / Resolution);
            }
            for (auto block = Zero<ASizeT>(); block < texels.size(); ++block)
            {
                texels[block] = multiplyAdd(values[block], Float8(weight), texels[block]);
            }
            weight *= Gain;
            lattice *= 2;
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

    Float8 WispNoise::at(const Float3x8& points) const noexcept
    {
        // askew: a rotation of thirds and two thirds, in texels
        constexpr auto PerWisp = static_cast<Float>(Resolution / Period);
        const auto third = Float8(PerWisp / static_cast<Float>(3));
        const auto twoThirds = third + third;
        const auto along = Float3x8(
            twoThirds * (points.soaX + points.soaZ) - third * points.soaY,
            twoThirds * (points.soaX + points.soaY) - third * points.soaZ,
            twoThirds * (points.soaY + points.soaZ) - third * points.soaX
        );
        const auto cellsX = floor(along.soaX);
        const auto cellsY = floor(along.soaY);
        const auto cellsZ = floor(along.soaZ);
        const auto withinX = along.soaX - cellsX;
        const auto withinY = along.soaY - cellsY;
        const auto withinZ = along.soaZ - cellsZ;

        // the 8 texels around each point: the table repeats
        const auto mask = Int8(static_cast<Int>(Resolution - One<ASizeT>()));
        const auto one = One<Int8>();
        const auto indexX = convert<Int8>(cellsX);
        const auto indexY = convert<Int8>(cellsY);
        const auto indexZ = convert<Int8>(cellsZ);
        constexpr auto RowBits = static_cast<Int>(std::countr_zero(Resolution));
        const auto lowX = indexX & mask;
        const auto highX = (indexX + one) & mask;
        const auto lowY = (indexY & mask) << RowBits;
        const auto highY = ((indexY + one) & mask) << RowBits;
        const auto lowZ = (indexZ & mask) << (2 * RowBits);
        const auto highZ = ((indexZ + one) & mask) << (2 * RowBits);
        const auto* const values = &texels.front()[Zero<ASizeT>()];
        const auto alongRow = [&](const Int8& row)
        {
            const auto low = gather(values, row | lowX);
            return multiplyAdd(gather(values, row | highX) - low, withinX, low);
        };
        const auto across = [&](const Int8& plane)
        {
            const auto low = alongRow(plane | lowY);
            return multiplyAdd(alongRow(plane | highY) - low, withinY, low);
        };
        const auto low = across(lowZ);
        return multiplyAdd(across(highZ) - low, withinZ, low);
    }
}
