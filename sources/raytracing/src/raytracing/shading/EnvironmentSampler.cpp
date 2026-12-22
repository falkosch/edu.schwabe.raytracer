#include "raytracing/shading/EnvironmentSampler.h"
#include "../../stdafx.h"

#include <algorithm>
#include <array>
#include <cmath>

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
        // by their indices (whole numbers below 2^24, which the lanes hold exactly)
        Float8 intervalOf(
            const std::vector<Float>& starts, const ASizeT count, const Float8& values, const Float8& tables
        ) noexcept
        {
            auto low = Zero<Float8>();
            auto high = Float8(static_cast<Float>(count));
            const auto offsets = tables * Float8(static_cast<Float>(count + One<ASizeT>()));
            for (auto step = count; step > One<ASizeT>(); step = (step + One<ASizeT>()) / Two<ASizeT>())
            {
                const auto middle = floor((low + high) * Half<Float8>());
                const auto above = values >= gather(starts.data(), convert<Int8>(offsets + middle));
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
          cellStarts(rows * (columns + 1)), densities(rows * columns), total(Zero<Float>()), empty(true),
          share(Zero<Float>())
    {
        // each cell's mean luminance over subColumns x subRows directions in it, at least one per texel, 8 at a time;
        // every cell has the same solid angle. The densities hold the weights until the total is known.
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
        // the directions first to first + 7 of a cell's
        const auto cellDirections = [&](const ASizeT row, const ASizeT column, const ASizeT first)
        {
            const auto indices = Float8(Indices) + Float8(static_cast<Float>(first));
            const auto inSubRows = floor((indices + Half<Float8>()) * perSubColumn);
            const auto inSubColumns = indices - inSubRows * Float8(static_cast<Float>(subColumns));
            const auto atColumns =
                multiplyAdd(inSubColumns + Half<Float8>(), perSubColumn, Float8(static_cast<Float>(column)));
            const auto atRows = multiplyAdd(inSubRows + Half<Float8>(), perSubRow, Float8(static_cast<Float>(row)));
            const auto azimuths = atColumns * perColumn;
            const auto heights = atRows * perRow - One<Float8>();
            return directionsAt(azimuths, heights);
        };
        std::vector<Float> rowTotals(rows);
#pragma omp parallel for
        for (auto rowIndex = 0; rowIndex < static_cast<int>(rows); ++rowIndex)
        {
            const auto row = static_cast<ASizeT>(rowIndex);
            auto rowTotal = Zero<Float>();
            for (auto column = Zero<ASizeT>(); column < columns; ++column)
            {
                auto sum = Zero<Float>();
                for (auto first = Zero<ASizeT>(); first < subCount; first += Lanes)
                {
                    const auto directions = cellDirections(row, column, first);
                    for (auto lane = Zero<ASizeT>(); lane < Lanes; ++lane)
                    {
                        sum += std::max(luminance(convert<Float4>(aos(directions, lane))), Zero<Float>());
                    }
                }
                const auto weight = sum / static_cast<Float>(subCount);
                densities[row * columns + column] = weight;
                rowTotal += weight;
            }
            rowTotals[row] = rowTotal;
        }
        for (auto row = Zero<ASizeT>(); row < rows; ++row)
        {
            total += rowTotals[row];
        }
        empty = !(total > Zero<Float>());
        if (empty)
        {
            // rows and cells by their size
            for (auto row = Zero<ASizeT>(); row <= rows; ++row)
            {
                rowStarts[row] = static_cast<Float>(row) / static_cast<Float>(rows);
            }
            for (auto row = Zero<ASizeT>(); row < rows; ++row)
            {
                for (auto column = Zero<ASizeT>(); column <= columns; ++column)
                {
                    cellStarts[row * (columns + 1) + column] = static_cast<Float>(column) / static_cast<Float>(columns);
                }
            }
            return;
        }

        // The peaks: the cells far brighter than the mean cell, the brightest first, if they hold enough of the light
        const auto solidAngle = static_cast<Float>(4) * Pi<Float>() / static_cast<Float>(rows * columns);
        const auto peakWeight = static_cast<Float>(PeakRatio) * total / static_cast<Float>(rows * columns);
        std::vector<ASizeT> peaks;
        for (auto cell = Zero<ASizeT>(); cell < densities.size(); ++cell)
        {
            if (densities[cell] > peakWeight)
            {
                peaks.push_back(cell);
            }
        }
        std::ranges::sort(peaks, [this](const ASizeT a, const ASizeT b)
        {
            return densities[a] > densities[b] || (densities[a] == densities[b] && a < b);
        });
        peaks.resize(std::min(peaks.size(), MaxPeakCells));
        // and the cells around them that hold their edges: a cell brighter than HaloRatio times the mean cell beside
        // a peak has a part of its light in a corner, which a sample by the cell's mean finds rarely and takes far
        // too bright (specks)
        const auto haloWeight = static_cast<Float>(HaloRatio) * total / static_cast<Float>(rows * columns);
        const auto cores = peaks.size();
        for (auto core = Zero<ASizeT>(); core < cores; ++core)
        {
            const auto row = peaks[core] / columns;
            const auto column = peaks[core] % columns;
            for (auto besideRow = row == Zero<ASizeT>() ? row : row - 1; besideRow <= std::min(row + 1, rows - 1);
                 ++besideRow)
            {
                for (const auto besideColumn : {(column + columns - 1) % columns, column, (column + 1) % columns})
                {
                    const auto cell = besideRow * columns + besideColumn;
                    if (densities[cell] > haloWeight && peaks.size() < MaxPeakCells
                        && std::ranges::find(peaks, cell) == peaks.end())
                    {
                        peaks.push_back(cell);
                    }
                }
            }
        }
        auto peakTotal = Zero<Float>();
        for (const auto cell : peaks)
        {
            peakTotal += densities[cell];
        }
        // not all of the light: the rest keeps cells to sample
        if (peakTotal * static_cast<Float>(MinPeakShare) < total || !(peakTotal < total))
        {
            peaks.clear();
            peakTotal = Zero<Float>();
        }
        share = peakTotal / total;
        std::vector<bool> isPeak(peaks.empty() ? Zero<ASizeT>() : densities.size());
        if (!peaks.empty())
        {
            const auto blocks = (peaks.size() + Lanes - One<ASizeT>()) / Lanes;
            peakStarts.resize(peaks.size() + 1);
            peakColumns.resize(peaks.size());
            peakRows.resize(peaks.size());
            // the middles and lights lane by lane, then as blocks (the lanes beyond the last: up, no light)
            std::vector<Float> middlesX(blocks * Lanes, Zero<Float>());
            std::vector<Float> middlesY(blocks * Lanes, One<Float>());
            std::vector<Float> middlesZ(blocks * Lanes, Zero<Float>());
            std::vector<Float> lights(blocks * Lanes, Zero<Float>());
            auto start = Zero<Float>();
            for (auto peak = Zero<ASizeT>(); peak < peaks.size(); ++peak)
            {
                const auto cell = peaks[peak];
                const auto row = cell / columns;
                const auto column = cell % columns;
                isPeak[cell] = true;
                peakStarts[peak] = start / peakTotal;
                start += densities[cell];
                peakColumns[peak] = static_cast<Float>(column);
                peakRows[peak] = static_cast<Float>(row);
                // the middle of its light: its directions weighed by their luminance
                auto middle = Zero<Float4>();
                for (auto first = Zero<ASizeT>(); first < subCount; first += Lanes)
                {
                    const auto directions = cellDirections(row, column, first);
                    for (auto lane = Zero<ASizeT>(); lane < Lanes; ++lane)
                    {
                        const auto direction = convert<Float4>(aos(directions, lane));
                        middle += direction * Float4(std::max(luminance(direction), Zero<Float>()));
                    }
                }
                middle = normalize3(middle);
                middlesX[peak] = x(middle);
                middlesY[peak] = y(middle);
                middlesZ[peak] = z(middle);
                lights[peak] = densities[cell] * solidAngle;
            }
            peakStarts[peaks.size()] = One<Float>();
            for (auto block = Zero<ASizeT>(); block < blocks; ++block)
            {
                alignas(YMM_ALIGNMENT) Float lanes[4][Lanes];
                for (auto lane = Zero<ASizeT>(); lane < Lanes; ++lane)
                {
                    lanes[0][lane] = middlesX[block * Lanes + lane];
                    lanes[1][lane] = middlesY[block * Lanes + lane];
                    lanes[2][lane] = middlesZ[block * Lanes + lane];
                    lanes[3][lane] = lights[block * Lanes + lane];
                }
                peakDirections.emplace_back(Float8(lanes[0]), Float8(lanes[1]), Float8(lanes[2]));
                peakLights.emplace_back(lanes[3]);
            }
        }

        // The rest: the rows' running sums of the cells that are no peaks, normalized, and the cells' in their rows
#pragma omp parallel for
        for (auto rowIndex = 0; rowIndex < static_cast<int>(rows); ++rowIndex)
        {
            const auto row = static_cast<ASizeT>(rowIndex);
            const auto starts = row * (columns + 1);
            auto rowTotal = Zero<Float>();
            for (auto column = Zero<ASizeT>(); column < columns; ++column)
            {
                const auto cell = row * columns + column;
                cellStarts[starts + column] = rowTotal;
                rowTotal += !isPeak.empty() && isPeak[cell] ? Zero<Float>() : densities[cell];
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
        auto restTotal = Zero<Float>();
        for (auto row = Zero<ASizeT>(); row < rows; ++row)
        {
            rowStarts[row] = restTotal;
            restTotal += rowTotals[row];
        }
        rowStarts[rows] = restTotal;
        for (auto& start : rowStarts)
        {
            start /= restTotal;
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

    bool EnvironmentSampler::hasPeaks() const noexcept
    {
        return !peakColumns.empty();
    }

    Float EnvironmentSampler::peakShare() const noexcept
    {
        return share;
    }

    Float3x8 EnvironmentSampler::sample(const Float8& xiX, const Float8& xiY, Float8& sampleDensities) const noexcept
    {
        if (!hasPeaks())
        {
            return sampleRest(xiX, xiY, sampleDensities);
        }
        // the peaks by their share of the light, the rest by the rest
        const auto shares = Float8(share);
        const auto inPeaks = xiY < shares;
        Float8 peakDensities, restDensities, sampledPeaks;
        const auto peaks = samplePeaks(xiX, min(xiY / shares, Float8(BelowOne)), peakDensities, sampledPeaks);
        const auto rest = sampleRest(
            xiX, clamp((xiY - shares) / (One<Float8>() - shares), Zero<Float8>(), Float8(BelowOne)), restDensities
        );
        sampleDensities = select(inPeaks, peakDensities, restDensities);
        return Float3x8(
            select(inPeaks, peaks.soaX, rest.soaX), select(inPeaks, peaks.soaY, rest.soaY),
            select(inPeaks, peaks.soaZ, rest.soaZ)
        );
    }

    Float3x8 EnvironmentSampler::samplePeaks(
        const Float8& xiX, const Float8& xiY, Float8& sampleDensities, Float8& sampled
    ) const noexcept
    {
        // a peak by its share of the peaks' light; within its cell, evenly in azimuth and height
        sampled = intervalOf(peakStarts, peakColumns.size(), xiY, Zero<Float8>());
        const auto atPeaks = convert<Int8>(sampled);
        const auto low = gather(peakStarts.data(), atPeaks);
        const auto widths = gather(peakStarts.data() + 1, atPeaks) - low;
        const auto inRow = clamp(
            (xiY - low) / select(widths > Zero<Float8>(), widths, One<Float8>()), Zero<Float8>(), Float8(BelowOne)
        );
        const auto sampledColumns = gather(peakColumns.data(), atPeaks);
        const auto sampledRows = gather(peakRows.data(), atPeaks);
        sampleDensities =
            gather(densities.data(), convert<Int8>(sampledRows * Float8(static_cast<Float>(columns)) + sampledColumns));
        const auto azimuths = (sampledColumns + xiX) / Float8(static_cast<Float>(columns));
        const auto heights = (sampledRows + inRow) * Float8(Two<Float>() / static_cast<Float>(rows)) - One<Float8>();
        return directionsAt(azimuths, heights);
    }

    Float EnvironmentSampler::peakIrradiance(
        const Float4& normal, const Float4& surfaceNormal, PeakValues& peakCosines
    ) const noexcept
    {
        auto sum = Zero<Float8>();
        const auto shadingNormal = convert<Float3>(normal);
        const auto geometricNormal = convert<Float3>(surfaceNormal);
        for (auto block = Zero<ASizeT>(); block < peakLights.size(); ++block)
        {
            const auto cosines = dot(peakDirections[block], shadingNormal);
            const auto seen =
                (cosines > Zero<Float8>()) & (dot(peakDirections[block], geometricNormal) > Zero<Float8>());
            const auto seenCosines = select(seen, cosines, Zero<Float8>());
            peakCosines.block(block * Lanes) = seenCosines;
            sum += peakLights[block] * seenCosines;
        }
        return horizontalSum(sum);
    }

    Float3x8
    EnvironmentSampler::sampleRest(const Float8& xiX, const Float8& xiY, Float8& sampleDensities) const noexcept
    {
        // a row by its share of the total, a cell by its share of the row; within it, evenly in azimuth and height
        const auto sampledRows = intervalOf(rowStarts, rows, xiY, Zero<Float8>());
        const auto atRows = convert<Int8>(sampledRows);
        const auto rowLow = gather(rowStarts.data(), atRows);
        const auto rowWidths = gather(rowStarts.data() + 1, atRows) - rowLow;
        const auto inRow = clamp((xiY - rowLow) / select(rowWidths > Zero<Float8>(), rowWidths, One<Float8>()),
                                 Zero<Float8>(), Float8(BelowOne));
        const auto sampledColumns = intervalOf(cellStarts, columns, xiX, sampledRows);
        // the cells' indices in lanes: whole numbers below 2^24, which the lanes hold exactly
        const auto atStarts =
            convert<Int8>(sampledRows * Float8(static_cast<Float>(columns + One<ASizeT>())) + sampledColumns);
        const auto cellLow = gather(cellStarts.data(), atStarts);
        const auto cellWidths = gather(cellStarts.data() + 1, atStarts) - cellLow;
        const auto inCell = clamp((xiX - cellLow) / select(cellWidths > Zero<Float8>(), cellWidths, One<Float8>()),
                                  Zero<Float8>(), Float8(BelowOne));
        sampleDensities =
            gather(densities.data(), convert<Int8>(sampledRows * Float8(static_cast<Float>(columns)) + sampledColumns));
        const auto azimuths = (sampledColumns + inCell) / Float8(static_cast<Float>(columns));
        const auto heights = (sampledRows + inRow) * Float8(Two<Float>() / static_cast<Float>(rows)) - One<Float8>();
        return directionsAt(azimuths, heights);
    }

    Float8 EnvironmentSampler::density(const Float3x8& directions) const noexcept
    {
        Float8 atColumns, atRows;
        cellsOf(directions, columns, rows, atColumns, atRows);
        if (empty)
        {
            return Zero<Float8>();
        }
        return gather(densities.data(), convert<Int8>(atRows * Float8(static_cast<Float>(columns)) + atColumns));
    }

    Float EnvironmentSampler::density(const Float4& direction) const noexcept
    {
        return x1(density(Float3x8(convert<Float3>(direction))));
    }

    Float EnvironmentSampler::irradiance(const Float4& normal) const noexcept
    {
        if (empty)
        {
            return Zero<Float>();
        }
        // the cosine to a cell's center (r sin a, h, -r cos a) is r (n_x sin a - n_z cos a) + n_y h: the azimuths' terms
        // once per column, 8 at a time
        alignas(YMM_ALIGNMENT) static constexpr Float Indices[Lanes] = {0, 1, 2, 3, 4, 5, 6, 7};
        const auto blocks = (columns + Lanes - One<ASizeT>()) / Lanes;
        std::array<Float8, MaxColumns / Lanes> azimuthTerms;
        const auto perColumn = Float8(Two<Float>() * Pi<Float>() / static_cast<Float>(columns));
        const auto normalX = Float8(x(normal));
        const auto normalZ = Float8(z(normal));
        for (auto block = Zero<ASizeT>(); block < blocks; ++block)
        {
            const auto atColumns = Float8(Indices) + Float8(static_cast<Float>(block * Lanes));
            Float8 sines, cosines;
            sincos((atColumns + Half<Float8>()) * perColumn, sines, cosines);
            azimuthTerms[block] = normalX * sines - normalZ * cosines;
        }
        // the cells' densities (their mean luminances per the total and their solid angle) by the cosines, row by row;
        // the lanes beyond the last column read its cell and count nothing. The height and radius once per row.
        const auto lastColumn = Float8(static_cast<Float>(columns - One<ASizeT>()));
        const auto columnCount = Float8(static_cast<Float>(columns));
        auto sum = Zero<Float>();
        for (auto row = Zero<ASizeT>(); row < rows; ++row)
        {
            const auto height =
                (static_cast<Float>(row) + Half<Float>()) * Two<Float>() / static_cast<Float>(rows) - One<Float>();
            const auto radii = Float8(std::sqrt(std::max(One<Float>() - height * height, Zero<Float>())));
            const auto heightTerms = Float8(y(normal) * height);
            const auto rowStart = Float8(static_cast<Float>(row * columns));
            auto rowSum = Zero<Float8>();
            for (auto block = Zero<ASizeT>(); block < blocks; ++block)
            {
                const auto atColumns = Float8(Indices) + Float8(static_cast<Float>(block * Lanes));
                const auto cellDensities = gather(densities.data(), convert<Int8>(rowStart + min(atColumns, lastColumn)));
                const auto cosines = max(multiplyAdd(radii, azimuthTerms[block], heightTerms), Zero<Float8>());
                rowSum += select(atColumns < columnCount, cellDensities * cosines, Zero<Float8>());
            }
            sum += horizontalSum(rowSum);
        }
        // a cell's mean luminance is its density times the total and its solid angle, 4 pi / (rows columns)
        const auto solidAngle = static_cast<Float>(4) * Pi<Float>() / static_cast<Float>(rows * columns);
        return sum * total * solidAngle * solidAngle;
    }
}
