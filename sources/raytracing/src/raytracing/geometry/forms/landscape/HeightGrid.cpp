#include "raytracing/geometry/forms/landscape/HeightGrid.h"
#include "../../../../stdafx.h"

#include <shading/sampling.h>

#include <algorithm>
#include <limits>

namespace raytracer
{
    namespace
    {
        [[nodiscard]] Float8 laneNumbers() noexcept
        {
            return Float8(Float4(0, 1, 2, 3), Float4(4, 5, 6, 7));
        }

        // The seed of the points' places: any, as they are of no landscape's own
        constexpr UInt_32 ShiftSeed = 0x67726964u;

        // From -HeightGrid::MaxShift to it by numbers of 16 bits
        [[nodiscard]] Float8 shifts(const UInt8_32& numbers) noexcept
        {
            const auto perStep = Float8(Two<Float>() * HeightGrid::MaxShift / static_cast<Float>(65535));
            return convert<Float8>(numbers) * perStep - Float8(HeightGrid::MaxShift);
        }
    }

    HeightGrid::HeightGrid(const Float2& size, const UInt_32 cells)
    {
        const auto longer = max(x(size), y(size));
        const auto along = Float2(static_cast<Float>(max(cells, One<UInt_32>())));
        // (the side's share of the longer one's cells, at least one)
        const auto counts = max(round(along * size / Float2(longer)), One<Float2>());
        spacing = size / counts;
        columns = static_cast<ASizeT>(x(counts)) + One<ASizeT>();
        rows = static_cast<ASizeT>(y(counts)) + One<ASizeT>();
        stride = strideOf(columns);
        heights.resize(rows * stride);
        xs.resize(rows * stride);
        zs.resize(rows * stride);

        const auto last = Float8(static_cast<Float>(columns - One<ASizeT>()));
        const auto halfColumns = Half<Float8>() * last;
        const auto halfRows = Half<Float>() * static_cast<Float>(rows - One<ASizeT>());
#pragma omp parallel for
        for (auto j = 0; j < static_cast<int>(rows); ++j)
        {
            const auto edgeRow = j == 0 || j == static_cast<int>(rows) - 1;
            for (auto i = Zero<ASizeT>(); i < stride; i += Float8::SIZE)
            {
                const auto first = static_cast<ASizeT>(j) * stride + i;
                const auto column = Float8(static_cast<Float>(i)) + laneNumbers();
                // (seeds by the column and the row, not by the place: the same point whatever the stride)
                const auto seeds = shading::deriveSeeds(
                    shading::deriveSeed(ShiftSeed, static_cast<UInt_32>(j)), static_cast<UInt_32>(i)
                );
                const auto inner = (column > Zero<Float8>()) & (column < last);
                const auto corner = edgeRow ? ~inner : inner ^ inner;
                const auto shiftX = select(inner, shifts(seeds & UInt8_32(0xffffu)), Zero<Float8>());
                const auto shiftZ = select(corner, Zero<Float8>(), edgeRow ? Zero<Float8>() : shifts(seeds >> 16u));
                store((column - halfColumns + shiftX) * Float8(x(spacing)), xs.data() + first);
                store((Float8(static_cast<Float>(j) - halfRows) + shiftZ) * Float8(y(spacing)), zs.data() + first);
            }
        }
    }

    ASizeT HeightGrid::strideOf(const ASizeT columns) noexcept
    {
        return (columns + Float8::SIZE - One<ASizeT>()) / Float8::SIZE * Float8::SIZE;
    }

    HeightGrid HeightGrid::coarser(const ASizeT steps) const
    {
        const auto step = max(steps, One<ASizeT>());
        // (the cells at the end may be narrower)
        const auto countOf = [step](const ASizeT points)
        {
            return (points - One<ASizeT>() + step - One<ASizeT>()) / step + One<ASizeT>();
        };
        HeightGrid grid;
        grid.columns = countOf(columns);
        grid.rows = countOf(rows);
        grid.stride = strideOf(grid.columns);
        const auto cellsOf = [](const HeightGrid& of)
        {
            return Float2(
                static_cast<Float>(of.columns - One<ASizeT>()), static_cast<Float>(of.rows - One<ASizeT>())
            );
        };
        grid.spacing = spacing * cellsOf(*this) / cellsOf(grid);
        // the points of 8 columns at a time (past the last one that one again)
        const auto last = Int8(static_cast<Int>(columns - One<ASizeT>()));
        const auto lanes = convert<Int8>(laneNumbers());
        const auto thin = [&](const Values& from, Values& to)
        {
            to.resize(grid.rows * grid.stride);
            for (auto j = Zero<ASizeT>(); j < grid.rows; ++j)
            {
                const auto* const row = from.data() + min(j * step, rows - One<ASizeT>()) * stride;
                for (auto i = Zero<ASizeT>(); i < grid.stride; i += Float8::SIZE)
                {
                    const auto at = min((lanes + Int8(static_cast<Int>(i))) * Int8(static_cast<Int>(step)), last);
                    store(gather(row, at), to.data() + j * grid.stride + i);
                }
            }
        };
        thin(heights, grid.heights);
        thin(xs, grid.xs);
        thin(zs, grid.zs);
        return grid;
    }

    ASizeT HeightGrid::getColumns() const noexcept
    {
        return columns;
    }

    ASizeT HeightGrid::getRows() const noexcept
    {
        return rows;
    }

    ASizeT HeightGrid::getStride() const noexcept
    {
        return stride;
    }

    Float2 HeightGrid::getSpacing() const noexcept
    {
        return spacing;
    }

    HeightGrid::Values& HeightGrid::getHeights() noexcept
    {
        return heights;
    }

    const HeightGrid::Values& HeightGrid::getHeights() const noexcept
    {
        return heights;
    }

    const HeightGrid::Values& HeightGrid::getXs() const noexcept
    {
        return xs;
    }

    const HeightGrid::Values& HeightGrid::getZs() const noexcept
    {
        return zs;
    }

    Float HeightGrid::lowest() const noexcept
    {
        auto least = std::numeric_limits<Float>::max();
        for (auto j = Zero<ASizeT>(); j < rows; ++j)
        {
            least = min(least, *std::min_element(heights.data() + j * stride, heights.data() + j * stride + columns));
        }
        return least;
    }

    Float HeightGrid::highest() const noexcept
    {
        auto most = std::numeric_limits<Float>::lowest();
        for (auto j = Zero<ASizeT>(); j < rows; ++j)
        {
            most = max(most, *std::max_element(heights.data() + j * stride, heights.data() + j * stride + columns));
        }
        return most;
    }
}
