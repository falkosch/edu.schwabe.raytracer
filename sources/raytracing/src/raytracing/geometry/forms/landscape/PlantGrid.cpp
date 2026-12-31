#include "raytracing/geometry/forms/landscape/PlantGrid.h"
#include "../../../../stdafx.h"

#include <cmath>
#include <limits>

namespace raytracer
{
    namespace
    {
        // A cell's plants, about: half a block
        constexpr auto PlantsPerCell = static_cast<Float>(4);

        // The most cells along a side
        constexpr auto MostCells = static_cast<Float>(1 << 20);
    }

    PlantGrid::PlantGrid(const Float2& size, const ASizeT plants) : halfSize(Half<Float2>() * size)
    {
        const auto count = max(static_cast<Float>(plants), One<Float>());
        const auto cell = max(std::sqrt(x(size) * y(size) * PlantsPerCell / count), max(x(size), y(size)) / MostCells);
        cellsPerUnit = One<Float>() / cell;
        columns = static_cast<ASizeT>(x(size) * cellsPerUnit) + One<ASizeT>();
        rows = static_cast<ASizeT>(y(size) * cellsPerUnit) + One<ASizeT>();
        blockOf.assign(columns * rows, None);
    }

    ASizeT PlantGrid::cellOf(const Float offset, const Float cellsPerUnit, const ASizeT cells) noexcept
    {
        return static_cast<ASizeT>(
            clamp(offset * cellsPerUnit, Zero<Float>(), static_cast<Float>(cells - One<ASizeT>()))
        );
    }

    void PlantGrid::add(const Float x, const Float z)
    {
        auto& last = blockOf[cellOf(z + vectorization::y(halfSize), cellsPerUnit, rows) * columns
            + cellOf(x + vectorization::x(halfSize), cellsPerUnit, columns)];
        if (last == None || blocks[last].count == Float8::SIZE)
        {
            const auto nowhere = Float8(std::numeric_limits<Float>::infinity());
            blocks.push_back({nowhere, nowhere, Zero<ASizeT>(), last});
            last = static_cast<UInt_32>(blocks.size() - One<ASizeT>());
        }
        auto& block = blocks[last];
        block.xs[block.count] = x;
        block.zs[block.count] = z;
        ++block.count;
    }

    void PlantGrid::addLine(const Float4& foot, const Float direction, const Float length, const Float distance)
    {
        const auto angle = direction * Pi<Float>() / static_cast<Float>(180);
        const auto way = Float4(vectorization::cos(angle), Zero<Float>(), vectorization::sin(angle), Zero<Float>());
        for (auto along = Two<Float>() * distance; along < length; along += distance)
        {
            const auto point = foot + way * Float4(along);
            add(vectorization::x(point), vectorization::z(point));
        }
    }

    bool PlantGrid::anyNearer(const Float x, const Float z, const Float distance) const noexcept
    {
        const auto fromX = x + vectorization::x(halfSize);
        const auto fromZ = z + vectorization::y(halfSize);
        const auto firstColumn = cellOf(fromX - distance, cellsPerUnit, columns);
        const auto lastColumn = cellOf(fromX + distance, cellsPerUnit, columns);
        const auto lastRow = cellOf(fromZ + distance, cellsPerUnit, rows);
        const auto squared = Float8(distance * distance);
        for (auto row = cellOf(fromZ - distance, cellsPerUnit, rows); row <= lastRow; ++row)
        {
            for (auto column = firstColumn; column <= lastColumn; ++column)
            {
                for (auto at = blockOf[row * columns + column]; at != None; at = blocks[at].next)
                {
                    const auto& block = blocks[at];
                    if (anyTrue(sqr(block.xs - Float8(x)) + sqr(block.zs - Float8(z)) < squared))
                    {
                        return true;
                    }
                }
            }
        }
        return false;
    }
}
