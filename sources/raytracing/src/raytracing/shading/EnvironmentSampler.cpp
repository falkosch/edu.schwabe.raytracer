#include "raytracing/shading/EnvironmentSampler.h"
#include "../../stdafx.h"

namespace raytracer
{
    namespace
    {
        constexpr ASizeT Lanes = Float8::SIZE;
        constexpr Float BelowOne = 0.99999994f;

        // The cell of the grid of the azimuth (columns) and the height (rows) towards 8 unit directions, as floats
        void cellsOf(const Float3x8& directions, Float8& columns, Float8& rows) noexcept
        {
            const auto turns = atan2(-directions.soaZ, directions.soaX) * Float8(One<Float>() / (Two<Float>() * Pi<Float>()));
            const auto azimuths = select(turns < Zero<Float8>(), turns + One<Float8>(), turns);
            const auto heights = clamp(directions.soaY, NegativeOne<Float8>(), One<Float8>());
            columns = min(floor(azimuths * Float8(static_cast<Float>(EnvironmentSampler::Columns))),
                          Float8(static_cast<Float>(EnvironmentSampler::Columns - 1)));
            rows = min(floor((heights + One<Float8>()) * Float8(Half<Float>() * static_cast<Float>(EnvironmentSampler::Rows))),
                       Float8(static_cast<Float>(EnvironmentSampler::Rows - 1)));
        }

        // The directions at the azimuths (turns of [0, 1)) and heights ([-1, 1])
        Float3x8 directionsAt(const Float8& azimuths, const Float8& heights) noexcept
        {
            Float8 sines, cosines;
            sincos(azimuths * Float8(Two<Float>() * Pi<Float>()), sines, cosines);
            const auto radii = vectorization::sqrt(max(One<Float8>() - heights * heights, Zero<Float8>()));
            return Float3x8(radii * sines, heights, -radii * cosines);
        }

        // Where 8 values of [0, 1) fall among the ascending starts of count intervals (from first on, the last start
        // count's 1): the interval's index, by bisection, the starts gathered lane by lane
        Float8 intervalOf(const std::vector<Float>& starts, const ASizeT first, const ASizeT count, const Float8& values,
                          const Float8& offsets) noexcept
        {
            auto low = Zero<Float8>();
            auto high = Float8(static_cast<Float>(count));
            alignas(YMM_ALIGNMENT) Float middles[Lanes];
            alignas(YMM_ALIGNMENT) Float lanesOffset[Lanes];
            store(offsets, lanesOffset);
            alignas(YMM_ALIGNMENT) Float bounds[Lanes];
            for (auto step = count; step > One<ASizeT>(); step = (step + One<ASizeT>()) / Two<ASizeT>())
            {
                const auto middle = floor((low + high) * Half<Float8>());
                store(middle, middles);
                for (auto lane = Zero<ASizeT>(); lane < Lanes; ++lane)
                {
                    bounds[lane] = starts[first + static_cast<ASizeT>(lanesOffset[lane]) + static_cast<ASizeT>(middles[lane])];
                }
                const auto above = values >= Float8(bounds);
                low = select(above, middle, low);
                high = select(above, high, middle);
            }
            return low;
        }
    }

    EnvironmentSampler::EnvironmentSampler(const std::function<Float(const Float4&)>& luminance)
        : rowStarts(Rows + 1), cellStarts(Rows * (Columns + 1)), densities(Rows * Columns), empty(true)
    {
        // each cell's mean luminance over its sub-samples, 8 at a time; every cell has the same solid angle
        alignas(YMM_ALIGNMENT) static constexpr Float Indices[Lanes] = {0.f, 1.f, 2.f, 3.f, 4.f, 5.f, 6.f, 7.f};
        constexpr auto subCount = SubSamples * SubSamples;
        static_assert(subCount % Lanes == 0);
        std::vector<Float> weights(Rows * Columns);
        for (auto row = Zero<ASizeT>(); row < Rows; ++row)
        {
            for (auto column = Zero<ASizeT>(); column < Columns; ++column)
            {
                auto sum = Zero<Float>();
                for (auto first = Zero<ASizeT>(); first < subCount; first += Lanes)
                {
                    const auto indices = Float8(Indices) + Float8(static_cast<Float>(first));
                    const auto subColumns = indices - floor(indices / Float8(static_cast<Float>(SubSamples)))
                        * Float8(static_cast<Float>(SubSamples));
                    const auto subRows = floor(indices / Float8(static_cast<Float>(SubSamples)));
                    const auto azimuths = (Float8(static_cast<Float>(column)) + (subColumns + Half<Float8>())
                                           / Float8(static_cast<Float>(SubSamples))) / Float8(static_cast<Float>(Columns));
                    const auto heights = (Float8(static_cast<Float>(row)) + (subRows + Half<Float8>())
                                          / Float8(static_cast<Float>(SubSamples))) * Float8(Two<Float>() / static_cast<Float>(Rows))
                        - One<Float8>();
                    Float3 directions[Lanes];
                    store(directionsAt(azimuths, heights), directions);
                    for (const auto& direction : directions)
                    {
                        sum += std::max(luminance(convert<Float4>(direction)), Zero<Float>());
                    }
                }
                weights[row * Columns + column] = sum / static_cast<Float>(subCount);
            }
        }

        // the rows' and the cells' running sums, normalized; the cells' densities: their probability per their solid
        // angle, 4 pi / (Rows Columns)
        auto total = Zero<Float>();
        for (auto row = Zero<ASizeT>(); row < Rows; ++row)
        {
            rowStarts[row] = total;
            auto rowTotal = Zero<Float>();
            for (auto column = Zero<ASizeT>(); column < Columns; ++column)
            {
                cellStarts[row * (Columns + 1) + column] = rowTotal;
                rowTotal += weights[row * Columns + column];
            }
            for (auto column = Zero<ASizeT>(); column <= Columns; ++column)
            {
                auto& start = cellStarts[row * (Columns + 1) + column];
                start = column == Columns ? One<Float>() : (rowTotal > Zero<Float>() ? start / rowTotal : static_cast<Float>(column) / Columns);
            }
            total += rowTotal;
        }
        rowStarts[Rows] = total;
        empty = !(total > Zero<Float>());
        if (empty)
        {
            return;
        }
        for (auto& start : rowStarts)
        {
            start /= total;
        }
        const auto cellSolidAngle = Float{4.f} * Pi<Float>() / static_cast<Float>(Rows * Columns);
        for (auto cell = Zero<ASizeT>(); cell < Rows * Columns; ++cell)
        {
            densities[cell] = weights[cell] / total / cellSolidAngle;
        }
    }

    bool EnvironmentSampler::black() const noexcept
    {
        return empty;
    }

    Float3x8 EnvironmentSampler::sample(const Float8& xiX, const Float8& xiY, Float8& sampleDensities) const noexcept
    {
        // a row by its share of the total, a cell by its share of the row; within it, evenly in azimuth and height
        const auto rows = intervalOf(rowStarts, Zero<ASizeT>(), Rows, xiY, Zero<Float8>());
        alignas(YMM_ALIGNMENT) Float lanesRow[Lanes];
        store(rows, lanesRow);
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
        const auto offsets = rows * Float8(static_cast<Float>(Columns + 1));
        const auto columns = intervalOf(cellStarts, Zero<ASizeT>(), Columns, xiX, offsets);
        alignas(YMM_ALIGNMENT) Float lanesColumn[Lanes];
        store(columns, lanesColumn);
        alignas(YMM_ALIGNMENT) Float cellLow[Lanes];
        alignas(YMM_ALIGNMENT) Float cellHigh[Lanes];
        alignas(YMM_ALIGNMENT) Float cellDensities[Lanes];
        for (auto lane = Zero<ASizeT>(); lane < Lanes; ++lane)
        {
            const auto row = static_cast<ASizeT>(lanesRow[lane]);
            const auto column = static_cast<ASizeT>(lanesColumn[lane]);
            cellLow[lane] = cellStarts[row * (Columns + 1) + column];
            cellHigh[lane] = cellStarts[row * (Columns + 1) + column + 1];
            cellDensities[lane] = densities[row * Columns + column];
        }
        const auto cellWidths = Float8(cellHigh) - Float8(cellLow);
        const auto inCell = clamp((xiX - Float8(cellLow)) / select(cellWidths > Zero<Float8>(), cellWidths, One<Float8>()),
                                  Zero<Float8>(), Float8(BelowOne));
        sampleDensities = Float8(cellDensities);
        const auto azimuths = (columns + inCell) / Float8(static_cast<Float>(Columns));
        const auto heights = (rows + inRow) * Float8(Two<Float>() / static_cast<Float>(Rows)) - One<Float8>();
        return directionsAt(azimuths, heights);
    }

    Float8 EnvironmentSampler::density(const Float3x8& directions) const noexcept
    {
        Float8 columns, rows;
        cellsOf(directions, columns, rows);
        alignas(YMM_ALIGNMENT) Float lanesColumn[Lanes];
        alignas(YMM_ALIGNMENT) Float lanesRow[Lanes];
        store(columns, lanesColumn);
        store(rows, lanesRow);
        alignas(YMM_ALIGNMENT) Float cellDensities[Lanes];
        for (auto lane = Zero<ASizeT>(); lane < Lanes; ++lane)
        {
            cellDensities[lane] = empty ? Zero<Float>()
                                        : densities[static_cast<ASizeT>(lanesRow[lane]) * Columns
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
