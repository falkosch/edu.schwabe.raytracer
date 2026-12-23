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

        // The grid: each hemisphere in rings around the y axis, the k-th from the pole between the heights
        // 1 - (k / n)^2 and 1 - ((k + 1) / n)^2 (n rings per hemisphere), cut into 8 k + 4 cells of equal azimuth: 4 at
        // the pole, every cell of the same solid angle, pi / (2 n^2), about as wide as high near the poles and 2.5
        // times as high as wide at the horizon, none across it. The rings count from +y down to -y, their cells one
        // ring after the other. A ring by the one coordinate of a sample and a cell of it by the other spread a hit's
        // samples evenly over the heights and the azimuths, as a grid of the azimuth and the height does. (That grid,
        // with as many cells in every row, had wedges 5 degrees long at the poles, whose directions lay 2.5 degrees
        // and more from the pole: a small sun straight above got no weight and no light. On the squares of an
        // equal-area map of each hemisphere, where a row of cells crosses all heights, the Clear Sky scene's ground
        // had 0.67 of noise for 0.47.)

        // How many cells a ring has that is the given number of rings from its pole
        [[nodiscard]] ASizeT cellsAround(const ASizeT fromPole) noexcept
        {
            return 8 * fromPole + 4;
        }

        // How many rings a ring lies from its pole
        [[nodiscard]] ASizeT fromPoleOf(const ASizeT ring, const ASizeT perHemisphere) noexcept
        {
            return ring < perHemisphere ? ring : 2 * perHemisphere - 1 - ring;
        }

        // How many cells the rings before a ring have: 4 k^2 from the upper pole on; below the horizon all but those
        // from the ring to the lower pole
        [[nodiscard]] ASizeT cellsBefore(const ASizeT ring, const ASizeT perHemisphere) noexcept
        {
            if (ring <= perHemisphere)
            {
                return 4 * ring * ring;
            }
            const auto left = 2 * perHemisphere - ring;
            return 8 * perHemisphere * perHemisphere - 4 * left * left;
        }

        // The ring of a cell
        [[nodiscard]] ASizeT ringOf(const ASizeT cell, const ASizeT perHemisphere) noexcept
        {
            auto low = Zero<ASizeT>();
            auto high = 2 * perHemisphere;
            while (high - low > 1)
            {
                const auto middle = (low + high) / 2;
                (cellsBefore(middle, perHemisphere) <= cell ? low : high) = middle;
            }
            return low;
        }

        // 8 rings: how far from their poles they lie, their cells' counts, how many cells the rings before them have
        // (whole numbers below 2^24, which the lanes hold exactly), and whether they lie below the horizon
        struct RingLanes
        {
            Float8 fromPole;
            Float8 counts;
            Float8 offsets;
            Float8::VectorBoolType below;
        };

        [[nodiscard]] RingLanes ringsAt(const Float8& rings, const ASizeT perHemisphere) noexcept
        {
            const auto count = Float8(static_cast<Float>(perHemisphere));
            const auto four = Float8(static_cast<Float>(4));
            const auto below = rings >= count;
            const auto fromPole = select(below, (count + count - One<Float8>()) - rings, rings);
            const auto left = fromPole + One<Float8>();
            return {
                fromPole, four * (fromPole + fromPole + One<Float8>()),
                select(below, (count + count) * four * count - four * left * left, four * fromPole * fromPole), below
            };
        }

        // The directions in cells of the rings: around, the cell and how far through it along the azimuth (in [0,
        // the ring's count)); across, how far through the ring from its upper edge (in [0, 1), even in the height)
        [[nodiscard]] Float3x8 directionsIn(
            const RingLanes& rings, const Float8& around, const Float8& across, const ASizeT perHemisphere
        ) noexcept
        {
            // 1 - |height|, from the ring's edge nearer to its pole
            const auto fromEdge = select(rings.below, One<Float8>() - across, across);
            const auto depths =
                (rings.fromPole * rings.fromPole + fromEdge * (rings.fromPole + rings.fromPole + One<Float8>()))
                / Float8(static_cast<Float>(perHemisphere * perHemisphere));
            const auto heights = One<Float8>() - depths;
            const auto radii = vectorization::sqrt(max(depths * (Two<Float8>() - depths), Zero<Float8>()));
            Float8 sines, cosines;
            sincos(around / rings.counts * Float8(Two<Float>() * Pi<Float>()), sines, cosines);
            return Float3x8(cosines * radii, select(rings.below, -heights, heights), sines * radii);
        }

        // The cells (their indices, whole numbers) towards 8 unit directions
        [[nodiscard]] Float8 cellsOf(const Float3x8& directions, const ASizeT perHemisphere) noexcept
        {
            const auto count = Float8(static_cast<Float>(perHemisphere));
            // 1 - |height| by the other two components: near a pole the height has no digits left for it
            const auto depths = (directions.soaX * directions.soaX + directions.soaZ * directions.soaZ)
                / (One<Float8>() + abs(directions.soaY));
            const auto fromPole =
                clamp(floor(vectorization::sqrt(depths) * count), Zero<Float8>(), count - One<Float8>());
            const auto rings = ringsAt(
                select(directions.soaY < Zero<Float8>(), (count + count - One<Float8>()) - fromPole, fromPole),
                perHemisphere
            );
            // the azimuth as a share of the turn, from +x on towards +z
            const auto turns = atan2(directions.soaX, directions.soaZ) * Float8(Half<Float>() / Pi<Float>());
            const auto shares = select(turns < Zero<Float8>(), turns + One<Float8>(), turns);
            return rings.offsets + clamp(floor(shares * rings.counts), Zero<Float8>(), rings.counts - One<Float8>());
        }

        // Where 8 values of [0, 1) fall among the ascending starts of each lane's intervals (the lane's count of them,
        // at most maxCount, and one start more, the last 1; they begin at the lane's offset): the interval's index, by
        // bisection, the starts gathered by their indices (whole numbers below 2^24, which the lanes hold exactly)
        [[nodiscard]] Float8 intervalOf(
            const std::vector<Float>& starts, const Float8& offsets, const Float8& counts, const ASizeT maxCount,
            const Float8& values
        ) noexcept
        {
            auto low = Zero<Float8>();
            auto high = counts;
            for (auto step = maxCount; step > One<ASizeT>(); step = (step + One<ASizeT>()) / Two<ASizeT>())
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
        : columns(columnsFor(texelsPerTurn)), hemisphereRings(roundUp(columns, 4) / 4),
          ringStarts(2 * hemisphereRings + 1), cellStarts(8 * hemisphereRings * hemisphereRings + 2 * hemisphereRings),
          densities(8 * hemisphereRings * hemisphereRings), total(Zero<Float>()), empty(true), share(Zero<Float>())
    {
        // each cell's mean luminance over subAround x subAcross directions in it, at least one per texel, 8 at a time;
        // every cell has the same solid angle. The densities hold the weights until the total is known.
        alignas(YMM_ALIGNMENT) static constexpr Float Indices[Lanes] = {0, 1, 2, 3, 4, 5, 6, 7};
        const auto texelsPerCell = (texelsPerTurn + columns - One<ASizeT>()) / columns;
        const auto subAround = roundUp(texelsPerCell, 2);
        const auto subAcross = roundUp(texelsPerCell, 4);
        const auto subCount = subAround * subAcross;
        static_assert(Lanes == 2 * 4);
        const auto ringCount = 2 * hemisphereRings;
        const auto cellCount = densities.size();
        const auto ringsBefore = [this](const ASizeT ring) { return cellsBefore(ring, hemisphereRings); };
        const auto cellsOfRing = [this](const ASizeT ring) { return cellsAround(fromPoleOf(ring, hemisphereRings)); };
        // the directions first to first + 7 of around x across in a ring's cell
        const auto cellDirections =
            [&](const RingLanes& ring, const ASizeT cell, const ASizeT first, const ASizeT around, const ASizeT across)
        {
            const auto perAround = Float8(One<Float>() / static_cast<Float>(around));
            const auto indices = Float8(Indices) + Float8(static_cast<Float>(first));
            const auto inAcross = floor((indices + Half<Float8>()) * perAround);
            const auto inAround = indices - inAcross * Float8(static_cast<Float>(around));
            return directionsIn(
                ring, multiplyAdd(inAround + Half<Float8>(), perAround, Float8(static_cast<Float>(cell))),
                (inAcross + Half<Float8>()) / Float8(static_cast<Float>(across)), hemisphereRings
            );
        };
        // (the rings near the horizon have the most cells: a few rings at a time to the next free thread)
        std::vector<Float> ringTotals(ringCount);
#pragma omp parallel for schedule(dynamic, 4)
        for (auto ringIndex = 0; ringIndex < static_cast<int>(ringCount); ++ringIndex)
        {
            const auto ring = static_cast<ASizeT>(ringIndex);
            const auto lanes = ringsAt(Float8(static_cast<Float>(ring)), hemisphereRings);
            const auto begin = ringsBefore(ring);
            const auto count = cellsOfRing(ring);
            auto ringTotal = Zero<Float>();
            for (auto cell = Zero<ASizeT>(); cell < count; ++cell)
            {
                auto sum = Zero<Float>();
                for (auto first = Zero<ASizeT>(); first < subCount; first += Lanes)
                {
                    const auto directions = cellDirections(lanes, cell, first, subAround, subAcross);
                    for (auto lane = Zero<ASizeT>(); lane < Lanes; ++lane)
                    {
                        sum += std::max(luminance(convert<Float4>(aos(directions, lane))), Zero<Float>());
                    }
                }
                const auto weight = sum / static_cast<Float>(subCount);
                densities[begin + cell] = weight;
                ringTotal += weight;
            }
            ringTotals[ring] = ringTotal;
        }
        for (auto ring = Zero<ASizeT>(); ring < ringCount; ++ring)
        {
            total += ringTotals[ring];
        }
        empty = !(total > Zero<Float>());
        if (empty)
        {
            // rings and cells by their size
            for (auto ring = Zero<ASizeT>(); ring <= ringCount; ++ring)
            {
                ringStarts[ring] = static_cast<Float>(ringsBefore(ring)) / static_cast<Float>(cellCount);
            }
            for (auto ring = Zero<ASizeT>(); ring < ringCount; ++ring)
            {
                const auto count = cellsOfRing(ring);
                for (auto cell = Zero<ASizeT>(); cell <= count; ++cell)
                {
                    cellStarts[ringsBefore(ring) + ring + cell] = static_cast<Float>(cell) / static_cast<Float>(count);
                }
            }
            return;
        }

        // The peaks: the cells far brighter than the mean cell, the brightest first, if they hold enough of the light
        const auto solidAngle = static_cast<Float>(4) * Pi<Float>() / static_cast<Float>(cellCount);
        const auto peakWeight = static_cast<Float>(PeakRatio) * total / static_cast<Float>(cellCount);
        std::vector<ASizeT> peaks;
        for (auto cell = Zero<ASizeT>(); cell < cellCount; ++cell)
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
        // A cell's mean luminance and the middle of its light (its directions weighed by their luminance) over
        // PeakDirections squared directions. The peaks light by these: a cell's few directions, one per texel, are
        // enough for a weight, but miss the corner of a sun that reaches into the cell.
        constexpr ASizeT PeakDirections = 16;
        static_assert(PeakDirections % Lanes == 0);
        const auto lightOf = [&](const ASizeT cell, Float4& middle)
        {
            const auto ring = ringOf(cell, hemisphereRings);
            const auto lanes = ringsAt(Float8(static_cast<Float>(ring)), hemisphereRings);
            middle = Zero<Float4>();
            auto light = Zero<Float>();
            for (auto first = Zero<ASizeT>(); first < PeakDirections * PeakDirections; first += Lanes)
            {
                const auto directions =
                    cellDirections(lanes, cell - ringsBefore(ring), first, PeakDirections, PeakDirections);
                for (auto lane = Zero<ASizeT>(); lane < Lanes; ++lane)
                {
                    const auto direction = convert<Float4>(aos(directions, lane));
                    const auto towards = std::max(luminance(direction), Zero<Float>());
                    middle += direction * Float4(towards);
                    light += towards;
                }
            }
            middle = light > Zero<Float>() ? normalize3(middle) : OneY<Float4>();
            return light / static_cast<Float>(PeakDirections * PeakDirections);
        };
        // The peaks' cells take those means as their weights, and so do the cells around them that hold their edges,
        // peaks too: a cell brighter than HaloRatio times the mean cell beside a peak has a part of its light in a
        // corner, which a sample by the cell's mean finds rarely and takes far too bright (specks), and which the
        // cell's own directions may miss altogether.
        const auto haloWeight = static_cast<Float>(HaloRatio) * total / static_cast<Float>(cellCount);
        const auto cores = peaks.size();
        std::vector<Float4> middles(cores);
        const auto takeMean = [&](const ASizeT cell, const Float mean)
        {
            total += mean - densities[cell];
            densities[cell] = mean;
        };
        for (auto core = Zero<ASizeT>(); core < cores; ++core)
        {
            takeMean(peaks[core], lightOf(peaks[core], middles[core]));
        }
        for (auto core = Zero<ASizeT>(); core < cores; ++core)
        {
            const auto ring = ringOf(peaks[core], hemisphereRings);
            const auto count = cellsOfRing(ring);
            const auto inRing = peaks[core] - ringsBefore(ring);
            for (auto beside = ring == Zero<ASizeT>() ? ring : ring - 1; beside <= std::min(ring + 1, ringCount - 1);
                 ++beside)
            {
                // the ring's cells that touch the peak's, around the turn: from the one before the first that begins
                // within the peak's azimuths to the one that holds their end
                const auto besideCount = cellsOfRing(beside);
                const auto first = (inRing * besideCount + count - 1) / count + besideCount - 1;
                const auto last = (inRing + 1) * besideCount / count + besideCount;
                for (auto at = first; at <= last; ++at)
                {
                    const auto cell = ringsBefore(beside) + at % besideCount;
                    if (peaks.size() == MaxPeakCells || std::ranges::find(peaks, cell) != peaks.end())
                    {
                        continue;
                    }
                    Float4 middle;
                    if (const auto mean = lightOf(cell, middle); mean > haloWeight)
                    {
                        takeMean(cell, mean);
                        peaks.push_back(cell);
                        middles.push_back(middle);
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
        std::vector<bool> isPeak(peaks.empty() ? Zero<ASizeT>() : cellCount);
        if (!peaks.empty())
        {
            const auto blocks = (peaks.size() + Lanes - One<ASizeT>()) / Lanes;
            peakStarts.resize(peaks.size() + 1);
            peakRings.resize(peaks.size());
            peakCells.resize(peaks.size());
            auto start = Zero<Float>();
            for (auto peak = Zero<ASizeT>(); peak < peaks.size(); ++peak)
            {
                const auto cell = peaks[peak];
                const auto ring = ringOf(cell, hemisphereRings);
                isPeak[cell] = true;
                peakStarts[peak] = start / peakTotal;
                start += densities[cell];
                peakRings[peak] = static_cast<Float>(ring);
                peakCells[peak] = static_cast<Float>(cell - ringsBefore(ring));
            }
            peakStarts[peaks.size()] = One<Float>();
            // the middles and lights as blocks (the lanes beyond the last: up, no light)
            for (auto block = Zero<ASizeT>(); block < blocks; ++block)
            {
                alignas(YMM_ALIGNMENT) Float lanes[4][Lanes];
                for (auto lane = Zero<ASizeT>(); lane < Lanes; ++lane)
                {
                    const auto peak = block * Lanes + lane;
                    const auto listed = peak < peaks.size();
                    const auto middle = listed ? middles[peak] : OneY<Float4>();
                    lanes[0][lane] = x(middle);
                    lanes[1][lane] = y(middle);
                    lanes[2][lane] = z(middle);
                    lanes[3][lane] = listed ? densities[peaks[peak]] * solidAngle : Zero<Float>();
                }
                peakDirections.emplace_back(Float8(lanes[0]), Float8(lanes[1]), Float8(lanes[2]));
                peakLights.emplace_back(lanes[3]);
            }
        }

        // The rest: the rings' running sums of the cells that are no peaks, normalized, and the cells' in their rings
#pragma omp parallel for schedule(dynamic, 4)
        for (auto ringIndex = 0; ringIndex < static_cast<int>(ringCount); ++ringIndex)
        {
            const auto ring = static_cast<ASizeT>(ringIndex);
            const auto begin = ringsBefore(ring);
            const auto count = cellsOfRing(ring);
            const auto starts = begin + ring;
            auto ringTotal = Zero<Float>();
            for (auto cell = Zero<ASizeT>(); cell < count; ++cell)
            {
                cellStarts[starts + cell] = ringTotal;
                ringTotal += !isPeak.empty() && isPeak[begin + cell] ? Zero<Float>() : densities[begin + cell];
            }
            for (auto cell = Zero<ASizeT>(); cell < count; ++cell)
            {
                auto& start = cellStarts[starts + cell];
                start = ringTotal > Zero<Float>() ? start / ringTotal
                                                  : static_cast<Float>(cell) / static_cast<Float>(count);
            }
            cellStarts[starts + count] = One<Float>();
            ringTotals[ring] = ringTotal;
        }
        auto restTotal = Zero<Float>();
        for (auto ring = Zero<ASizeT>(); ring < ringCount; ++ring)
        {
            ringStarts[ring] = restTotal;
            restTotal += ringTotals[ring];
        }
        ringStarts[ringCount] = restTotal;
        for (auto& start : ringStarts)
        {
            start /= restTotal;
        }
        // the cells' probabilities per their solid angle
        const auto perWeight = One<Float>() / solidAngle / total;
        for (auto& density : densities)
        {
            density *= perWeight;
        }
        if (!peaks.empty())
        {
            densitiesOfRest = densities;
            for (const auto cell : peaks)
            {
                densitiesOfRest[cell] = Zero<Float>();
            }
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
        return !peakRings.empty();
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
        // a peak by its share of the peaks' light; within its cell, evenly
        const auto peakCount = peakRings.size();
        sampled = intervalOf(peakStarts, Zero<Float8>(), Float8(static_cast<Float>(peakCount)), peakCount, xiY);
        const auto atPeaks = convert<Int8>(sampled);
        const auto low = gather(peakStarts.data(), atPeaks);
        const auto widths = gather(peakStarts.data() + 1, atPeaks) - low;
        const auto inRing = clamp(
            (xiY - low) / select(widths > Zero<Float8>(), widths, One<Float8>()), Zero<Float8>(), Float8(BelowOne)
        );
        const auto rings = ringsAt(gather(peakRings.data(), atPeaks), hemisphereRings);
        const auto cells = gather(peakCells.data(), atPeaks);
        sampleDensities = gather(densities.data(), convert<Int8>(rings.offsets + cells));
        return directionsIn(rings, cells + xiX, inRing, hemisphereRings);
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
        // a ring by its share of the total, a cell by its share of the ring; within it, evenly
        const auto ringCount = 2 * hemisphereRings;
        const auto sampledRings =
            intervalOf(ringStarts, Zero<Float8>(), Float8(static_cast<Float>(ringCount)), ringCount, xiY);
        const auto atRings = convert<Int8>(sampledRings);
        const auto ringLow = gather(ringStarts.data(), atRings);
        const auto ringWidths = gather(ringStarts.data() + 1, atRings) - ringLow;
        const auto inRing = clamp((xiY - ringLow) / select(ringWidths > Zero<Float8>(), ringWidths, One<Float8>()),
                                  Zero<Float8>(), Float8(BelowOne));
        // a ring's starts begin after those of the rings before it, each of which has one more than cells
        const auto rings = ringsAt(sampledRings, hemisphereRings);
        const auto starts = rings.offsets + sampledRings;
        const auto sampledCells =
            intervalOf(cellStarts, starts, rings.counts, cellsAround(hemisphereRings - One<ASizeT>()), xiX);
        const auto atStarts = convert<Int8>(starts + sampledCells);
        const auto cellLow = gather(cellStarts.data(), atStarts);
        const auto cellWidths = gather(cellStarts.data() + 1, atStarts) - cellLow;
        const auto inCell = clamp((xiX - cellLow) / select(cellWidths > Zero<Float8>(), cellWidths, One<Float8>()),
                                  Zero<Float8>(), Float8(BelowOne));
        sampleDensities = gather(densities.data(), convert<Int8>(rings.offsets + sampledCells));
        return directionsIn(rings, sampledCells + inCell, inRing, hemisphereRings);
    }

    Float8 EnvironmentSampler::density(const Float3x8& directions) const noexcept
    {
        if (empty)
        {
            return Zero<Float8>();
        }
        return gather(densities.data(), convert<Int8>(cellsOf(directions, hemisphereRings)));
    }

    Float EnvironmentSampler::density(const Float4& direction) const noexcept
    {
        return x1(density(Float3x8(convert<Float3>(direction))));
    }

    Float8 EnvironmentSampler::restDensity(const Float3x8& directions) const noexcept
    {
        if (empty)
        {
            return Zero<Float8>();
        }
        const auto& rest = densitiesOfRest.empty() ? densities : densitiesOfRest;
        return gather(rest.data(), convert<Int8>(cellsOf(directions, hemisphereRings)));
    }

    Float EnvironmentSampler::irradiance(const Float4& normal) const noexcept
    {
        if (empty)
        {
            return Zero<Float>();
        }
        // the cells' densities (their mean luminances per the total and their solid angle) by the cosines at their
        // middles, 8 cells of a ring at a time; the lanes beyond its last cell read that one and count nothing
        alignas(YMM_ALIGNMENT) static constexpr Float Indices[Lanes] = {0, 1, 2, 3, 4, 5, 6, 7};
        const auto towards = convert<Float3>(normal);
        auto sum = Zero<Float>();
        for (auto ring = Zero<ASizeT>(); ring < 2 * hemisphereRings; ++ring)
        {
            const auto lanes = ringsAt(Float8(static_cast<Float>(ring)), hemisphereRings);
            const auto count = cellsAround(fromPoleOf(ring, hemisphereRings));
            const auto counts = Float8(static_cast<Float>(count));
            const auto begin = Float8(static_cast<Float>(cellsBefore(ring, hemisphereRings)));
            auto ringSum = Zero<Float8>();
            for (auto first = Zero<ASizeT>(); first < count; first += Lanes)
            {
                const auto cells = Float8(Indices) + Float8(static_cast<Float>(first));
                const auto cellDensities =
                    gather(densities.data(), convert<Int8>(begin + min(cells, counts - One<Float8>())));
                const auto cosines = max(
                    dot(directionsIn(lanes, cells + Half<Float8>(), Half<Float8>(), hemisphereRings), towards),
                    Zero<Float8>()
                );
                ringSum += select(cells < counts, cellDensities * cosines, Zero<Float8>());
            }
            sum += horizontalSum(ringSum);
        }
        // a cell's mean luminance is its density times the total and its solid angle
        const auto solidAngle = static_cast<Float>(4) * Pi<Float>() / static_cast<Float>(densities.size());
        return sum * total * solidAngle * solidAngle;
    }
}
