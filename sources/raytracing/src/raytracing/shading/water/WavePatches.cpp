#include "raytracing/shading/water/WavePatches.h"
#include "../../../stdafx.h"

#include <cmath>

namespace raytracer
{
    WavePatches::WavePatches(std::shared_ptr<const WaterWaves> wavesIn) noexcept : waves(std::move(wavesIn))
    {
        constexpr auto Finest = -9;
        for (auto level = Zero<ASizeT>(); level < Levels; ++level)
        {
            cells[level] = std::ldexp(waves->getUnitsPerMeter(), Finest + static_cast<int>(level));
        }
    }

    const std::shared_ptr<const WaterWaves>& WavePatches::getWaves() const noexcept
    {
        return waves;
    }

    Float WavePatches::cellOf(const ASizeT level) const noexcept
    {
        return cells[level];
    }

    Float WavePatches::widthOf(const ASizeT level) const noexcept
    {
        // (of a wave as long as two cells half is left, of one as long as a cell a twentieth)
        return OneHalf<Float>() * cells[level];
    }

    const WavePatch& WavePatches::at(const ASizeT level, const Int_32 x, const Int_32 z) noexcept
    {
        return patches.get(
            TileKey{x, z, static_cast<UInt_32>(level), Zero<UInt_32>()},
            [&](WavePatch& patch) { fill(level, x, z, patch); }
        );
    }

    ASizeT WavePatches::size() const noexcept
    {
        return patches.size();
    }

    void WavePatches::fill(const ASizeT level, const Int_32 x, const Int_32 z, WavePatch& patch) const noexcept
    {
        const auto cell = cells[level];
        const auto width = widthOf(level);
        const auto placeOf = [cell](const Int_32 tile, const ASizeT node)
        {
            return cell * static_cast<Float>(
                static_cast<Int_64>(tile) * static_cast<Int_64>(WavePatch::Cells) + static_cast<Int_64>(node)
            );
        };
        for (auto row = Zero<ASizeT>(); row < WavePatch::Cells; ++row)
        {
            const auto placeZ = placeOf(z, row);
            for (auto column = Zero<ASizeT>(); column < WavePatch::Cells; ++column)
            {
                const auto index = row * WavePatch::Cells + column;
                const auto motion = waves->motionOf(
                    Float4(placeOf(x, column), Zero<Float>(), placeZ, One<Float>()), width
                );
                patch.shiftX[index] = vectorization::x(motion.shift);
                patch.height[index] = vectorization::y(motion.shift);
                patch.shiftZ[index] = vectorization::z(motion.shift);
                patch.slopeX[index] = vectorization::x(motion.slopes);
                patch.slopeZ[index] = vectorization::z(motion.slopes);
                patch.area[index] = motion.area;
            }
        }
    }
}
