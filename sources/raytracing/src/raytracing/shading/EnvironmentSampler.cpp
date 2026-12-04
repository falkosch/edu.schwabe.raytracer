#include "raytracing/shading/EnvironmentSampler.h"
#include "../../stdafx.h"

#include <algorithm>

namespace raytracer
{
    namespace
    {
        constexpr ASizeT Lanes = Float8::SIZE;
        constexpr auto BelowOne = static_cast<Float>(0.99999994);

        // The columns of a grid for an image of as many texels per turn: an even number
        [[nodiscard]] ASizeT columnsFor(const ASizeT texelsPerTurn) noexcept
        {
            return std::clamp(
                texelsPerTurn + texelsPerTurn % Two<ASizeT>(), EnvironmentSampler::MinColumns,
                EnvironmentSampler::MaxColumns
            );
        }

        // The value rounded up to a multiple of the step
        [[nodiscard]] ASizeT roundUp(const ASizeT value, const ASizeT step) noexcept
        {
            return (value + step - One<ASizeT>()) / step * step;
        }

        // The cell of the grid of the azimuth (columnCount) and the height (rowCount) towards 8 unit directions, as
        // floats
        void cellsOf(
            const Float3x8& directions, const ASizeT columnCount, const ASizeT rowCount, Float8& columns, Float8& rows
        ) noexcept
        {
            const auto turns = atan2(-directions.soaZ, directions.soaX) * Float8(One<Float>() / (Two<Float>() * Pi<Float>()));
            const auto azimuths = select(turns < Zero<Float8>(), turns + One<Float8>(), turns);
            const auto heights = clamp(directions.soaY, NegativeOne<Float8>(), One<Float8>());
            columns = min(floor(azimuths * Float8(static_cast<Float>(columnCount))),
                          Float8(static_cast<Float>(columnCount - One<ASizeT>())));
            rows = min(floor((heights + One<Float8>()) * Float8(Half<Float>() * static_cast<Float>(rowCount))),
                       Float8(static_cast<Float>(rowCount - One<ASizeT>())));
        }

        // The directions at the azimuths (turns of [0, 1)) and heights ([-1, 1])
        Float3x8 directionsAt(const Float8& azimuths, const Float8& heights) noexcept
        {
            Float8 sines, cosines;
            sincos(azimuths * Float8(Two<Float>() * Pi<Float>()), sines, cosines);
            const auto radii = vectorization::sqrt(max(One<Float8>() - heights * heights, Zero<Float8>()));
            return Float3x8(radii * sines, heights, -radii * cosines);
        }

        // Where 8 values of [0, 1) fall among the ascending starts of count intervals (count + 1 of them, the last
        // start 1, of each lane's table one after the other): the interval's index, by bisection, the starts gathered
        // lane by lane
        Float8 intervalOf(
            const std::vector<Float>& starts, const ASizeT count, const Float8& values, const Float8& tables
        ) noexcept
        {
            auto low = Zero<Float8>();
            auto high = Float8(static_cast<Float>(count));
            alignas(YMM_ALIGNMENT) Float middles[Lanes];
            alignas(YMM_ALIGNMENT) Float lanesTable[Lanes];
            store(tables, lanesTable);
            alignas(YMM_ALIGNMENT) Float bounds[Lanes];
            for (auto step = count; step > One<ASizeT>(); step = (step + One<ASizeT>()) / Two<ASizeT>())
            {
                const auto middle = floor((low + high) * Half<Float8>());
                store(middle, middles);
                for (auto lane = Zero<ASizeT>(); lane < Lanes; ++lane)
                {
                    bounds[lane] = starts[static_cast<ASizeT>(lanesTable[lane]) * (count + One<ASizeT>())
                                          + static_cast<ASizeT>(middles[lane])];
                }
                const auto above = values >= Float8(bounds);
                low = select(above, middle, low);
                high = select(above, high, middle);
            }
            return low;
        }
    }

    EnvironmentSampler::EnvironmentSampler(
        const std::function<Float(const Float4&)>& luminance, const ASizeT texelsPerTurn
    )
        : columns(columnsFor(texelsPerTurn)), rows(columns / Two<ASizeT>()), rowStarts(rows + 1),
          cellStarts(rows * (columns + 1)), densities(rows * columns), empty(true)
    {
        // each cell's mean luminance over subColumns x subRows directions in it, at least one per texel, 8 at a time;
        // every cell has the same solid angle. The rows' running sums, normalized, with them; the densities hold the
        // weights until the total is known.
        alignas(YMM_ALIGNMENT) static constexpr Float Indices[Lanes] = {0, 1, 2, 3, 4, 5, 6, 7};
        const auto texelsPerCell = (texelsPerTurn + columns - One<ASizeT>()) / columns;
        const auto subColumns = roundUp(texelsPerCell, 4);
        const auto subRows = roundUp(texelsPerCell, 2);
        const auto subCount = subColumns * subRows;
        static_assert(Lanes == 4 * 2);
        const auto perSubColumn = Float8(One<Float>() / static_cast<Float>(subColumns));
        const auto perSubRow = Float8(One<Float>() / static_cast<Float>(subRows));
        const auto perColumn = Float8(One<Float>() / static_cast<Float>(columns));
        const auto perRow = Float8(Two<Float>() / static_cast<Float>(rows));
        std::vector<Float> rowTotals(rows);
#pragma omp parallel for
        for (auto rowIndex = 0; rowIndex < static_cast<int>(rows); ++rowIndex)
        {
            const auto row = static_cast<ASizeT>(rowIndex);
            const auto starts = row * (columns + 1);
            auto rowTotal = Zero<Float>();
            for (auto column = Zero<ASizeT>(); column < columns; ++column)
            {
                auto sum = Zero<Float>();
                for (auto first = Zero<ASizeT>(); first < subCount; first += Lanes)
                {
                    const auto indices = Float8(Indices) + Float8(static_cast<Float>(first));
                    const auto inSubRows = floor((indices + Half<Float8>()) * perSubColumn);
                    const auto inSubColumns = indices - inSubRows * Float8(static_cast<Float>(subColumns));
                    const auto atColumns = multiplyAdd(
                        inSubColumns + Half<Float8>(), perSubColumn, Float8(static_cast<Float>(column))
                    );
                    const auto atRows =
                        multiplyAdd(inSubRows + Half<Float8>(), perSubRow, Float8(static_cast<Float>(row)));
                    const auto azimuths = atColumns * perColumn;
                    const auto heights = atRows * perRow - One<Float8>();
                    Float3 directions[Lanes];
                    store(directionsAt(azimuths, heights), directions);
                    for (const auto& direction : directions)
                    {
                        sum += std::max(luminance(convert<Float4>(direction)), Zero<Float>());
                    }
                }
                const auto weight = sum / static_cast<Float>(subCount);
                densities[row * columns + column] = weight;
                cellStarts[starts + column] = rowTotal;
                rowTotal += weight;
            }
            for (auto column = Zero<ASizeT>(); column < columns; ++column)
            {
                auto& start = cellStarts[starts + column];
                start = rowTotal > Zero<Float>() ? start / rowTotal
                                                 : static_cast<Float>(column) / static_cast<Float>(columns);
            }
            cellStarts[starts + columns] = One<Float>();
            rowTotals[row] = rowTotal;
        }

        auto total = Zero<Float>();
        for (auto row = Zero<ASizeT>(); row < rows; ++row)
        {
            rowStarts[row] = total;
            total += rowTotals[row];
        }
        rowStarts[rows] = total;
        empty = !(total > Zero<Float>());
        if (empty)
        {
            return;
        }
        for (auto& start : rowStarts)
        {
            start /= total;
        }
        // the cells' probabilities per their solid angle, 4 pi / (rows columns)
        const auto perWeight = static_cast<Float>(rows * columns) / (static_cast<Float>(4) * Pi<Float>()) / total;
        for (auto& density : densities)
        {
            density *= perWeight;
        }
    }

    ASizeT EnvironmentSampler::columnCount() const noexcept
    {
        return columns;
    }

    bool EnvironmentSampler::black() const noexcept
    {
        return empty;
    }

    Float3x8 EnvironmentSampler::sample(const Float8& xiX, const Float8& xiY, Float8& sampleDensities) const noexcept
    {
        // a row by its share of the total, a cell by its share of the row; within it, evenly in azimuth and height
        const auto sampledRows = intervalOf(rowStarts, rows, xiY, Zero<Float8>());
        alignas(YMM_ALIGNMENT) Float lanesRow[Lanes];
        store(sampledRows, lanesRow);
        alignas(YMM_ALIGNMENT) Float rowLow[Lanes];
        alignas(YMM_ALIGNMENT) Float rowHigh[Lanes];
        for (auto lane = Zero<ASizeT>(); lane < Lanes; ++lane)
        {
            const auto row = static_cast<ASizeT>(lanesRow[lane]);
            rowLow[lane] = rowStarts[row];
            rowHigh[lane] = rowStarts[row + 1];
        }
        const auto rowWidths = Float8(rowHigh) - Float8(rowLow);
        const auto inRow = clamp((xiY - Float8(rowLow)) / select(rowWidths > Zero<Float8>(), rowWidths, One<Float8>()),
                                 Zero<Float8>(), Float8(BelowOne));
        const auto sampledColumns = intervalOf(cellStarts, columns, xiX, sampledRows);
        alignas(YMM_ALIGNMENT) Float lanesColumn[Lanes];
        store(sampledColumns, lanesColumn);
        alignas(YMM_ALIGNMENT) Float cellLow[Lanes];
        alignas(YMM_ALIGNMENT) Float cellHigh[Lanes];
        alignas(YMM_ALIGNMENT) Float cellDensities[Lanes];
        for (auto lane = Zero<ASizeT>(); lane < Lanes; ++lane)
        {
            const auto row = static_cast<ASizeT>(lanesRow[lane]);
            const auto column = static_cast<ASizeT>(lanesColumn[lane]);
            cellLow[lane] = cellStarts[row * (columns + 1) + column];
            cellHigh[lane] = cellStarts[row * (columns + 1) + column + 1];
            cellDensities[lane] = densities[row * columns + column];
        }
        const auto cellWidths = Float8(cellHigh) - Float8(cellLow);
        const auto inCell = clamp((xiX - Float8(cellLow)) / select(cellWidths > Zero<Float8>(), cellWidths, One<Float8>()),
                                  Zero<Float8>(), Float8(BelowOne));
        sampleDensities = Float8(cellDensities);
        const auto azimuths = (sampledColumns + inCell) / Float8(static_cast<Float>(columns));
        const auto heights = (sampledRows + inRow) * Float8(Two<Float>() / static_cast<Float>(rows)) - One<Float8>();
        return directionsAt(azimuths, heights);
    }

    Float8 EnvironmentSampler::density(const Float3x8& directions) const noexcept
    {
        Float8 atColumns, atRows;
        cellsOf(directions, columns, rows, atColumns, atRows);
        alignas(YMM_ALIGNMENT) Float lanesColumn[Lanes];
        alignas(YMM_ALIGNMENT) Float lanesRow[Lanes];
        store(atColumns, lanesColumn);
        store(atRows, lanesRow);
        alignas(YMM_ALIGNMENT) Float cellDensities[Lanes];
        for (auto lane = Zero<ASizeT>(); lane < Lanes; ++lane)
        {
            cellDensities[lane] = empty ? Zero<Float>()
                                        : densities[static_cast<ASizeT>(lanesRow[lane]) * columns
                                                    + static_cast<ASizeT>(lanesColumn[lane])];
        }
        return Float8(cellDensities);
    }

    Float EnvironmentSampler::density(const Float4& direction) const noexcept
    {
        Float3 lanes[Lanes];
        for (auto& lane : lanes)
        {
            lane = convert<Float3>(direction);
        }
        alignas(YMM_ALIGNMENT) Float values[Lanes];
        store(density(Float3x8(lanes)), values);
        return values[0];
    }
}
