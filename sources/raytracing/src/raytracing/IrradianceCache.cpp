#include "raytracing/IrradianceCache.h"
#include "../stdafx.h"

#include "raytracing/shading/SpectralContext.h"

#include <cassert>
#include <ranges>

namespace raytracer
{
    namespace
    {
        // the least error estimate a weight takes, so that a query at a record's point stays finite
        constexpr auto LeastError = static_cast<Float>(1e-3);

        // how far a point may lie behind a record (Ward's in-front test), relative to the record's radius
        constexpr auto BehindTolerance = static_cast<Float>(0.05);

        // the weight of the normals' term in the error estimate: half of Ward's, so that a record is valid up to 16
        // instead of 8 degrees from its normal at a = 0.1. With Ward's, records on curved surfaces (a sphere in a
        // preview) covered too few pixels for the finest grid, and the hits between them traced their own rays.
        const auto NormalWeight = Half<Float>();

        // the bits per axis of a cell key, and the offset that keeps the cell coordinates positive
        constexpr UInt_64 KeyBits = 21;
        constexpr Int_32 KeyOffset = 1 << 20;

        // where the lanes without a record lie: beyond every scene, and its square is still a number
        constexpr auto NoRecordPosition = static_cast<Float>(1e18);
    }

    IrradianceCache::RecordLanes::RecordLanes() noexcept
        : positions(Float3(NoRecordPosition)), normals(Zero<Float3>()), radii(One<Float8>()), indices(), count()
    {
    }

    void IrradianceCache::RecordLanes::read(const std::vector<IrradianceRecord>& setRecords) noexcept
    {
        Float3 lanePositions[Size];
        Float3 laneNormals[Size];
        radii = One<Float8>();
        for (auto lane = Zero<ASizeT>(); lane < Size; ++lane)
        {
            lanePositions[lane] = Float3(NoRecordPosition);
            laneNormals[lane] = Zero<Float3>();
        }
        for (auto lane = Zero<ASizeT>(); lane < count; ++lane)
        {
            const auto& record = setRecords[indices[lane]];
            lanePositions[lane] = convert<Float3>(record.position);
            laneNormals[lane] = convert<Float3>(record.normal);
            radii[lane] = record.validRadius();
        }
        positions = Float3x8(lanePositions);
        normals = Float3x8(laneNormals);
    }

    IrradianceCache::IrradianceCache(
        const SpectralContext* const contextsIn, const ASizeT contextCountIn, const ASizeT contextsPerSetIn,
        const Float accuracyIn
    )
        : contexts(contextsIn), contextCount(contextCountIn), contextsPerSet(contextsPerSetIn), accuracy(accuracyIn),
          records(contextCountIn / contextsPerSetIn), levels(contextCountIn / contextsPerSetIn)
    {
        assert(contextsPerSet > Zero<ASizeT>() && contextsPerSet <= spectral::SPECTRAL_SAMPLES);
        assert(contextCount % contextsPerSet == Zero<ASizeT>());
    }

    ASizeT IrradianceCache::contextIndex(const SpectralContext* const context) const noexcept
    {
        if (context < contexts || context >= contexts + contextCount)
        {
            return contextCount;
        }
        return static_cast<ASizeT>(context - contexts);
    }

    ASizeT IrradianceCache::getContextCount() const noexcept
    {
        return contextCount;
    }

    ASizeT IrradianceCache::getSetCount() const noexcept
    {
        return records.size();
    }

    Float IrradianceCache::getAccuracy() const noexcept
    {
        return accuracy;
    }

    ASizeT IrradianceCache::size() const noexcept
    {
        auto count = Zero<ASizeT>();
        for (const auto& setRecords : records)
        {
            count += setRecords.size();
        }
        return count;
    }

    bool IrradianceCache::fits(const ASizeT contextCountIn, const ASizeT contextsPerSetIn) const noexcept
    {
        return contextCount == contextCountIn && contextsPerSet == contextsPerSetIn;
    }

    void IrradianceCache::setContexts(const SpectralContext* const contextsIn) noexcept
    {
        contexts = contextsIn;
    }

    UInt_64 IrradianceCache::cellKey(const Int4& cell) noexcept
    {
        const auto offset = cell + Int4(KeyOffset);
        return static_cast<UInt_64>(x(offset)) | (static_cast<UInt_64>(y(offset)) << KeyBits)
            | (static_cast<UInt_64>(z(offset)) << (KeyBits + KeyBits));
    }

    Float IrradianceCache::interpolate(
        const ASizeT context, const Float4& position, const Float4& normal, spectral::Spectrum& irradiance
    ) const noexcept
    {
        const auto set = context / contextsPerSet;
        const auto first = set * contextsPerSet;
        const auto& setRecords = records[set];
        const auto inverseAccuracy = reciprocal(accuracy);
        // the weighted sums of the records of each context of the set, and the contexts that have any
        alignas(YMM_ALIGNMENT) spectral::SpectralVector sums[spectral::SPECTRAL_SAMPLES];
        for (auto i = Zero<ASizeT>(); i < contextsPerSet; ++i)
        {
            sums[i] = Zero<spectral::SpectralVector>();
        }
        auto summed = Zero<UInt_32>();
        auto weightSum = Zero<Float>();
        const auto queryPosition = Float3x8(convert<Float3>(position));
        const auto queryNormal = Float3x8(convert<Float3>(normal));
        for (const auto& [cellSize, cells] : levels[set])
        {
            const auto cell = cells.find(cellKey(convert<Int4>(floor(position / Float4(cellSize)))));
            if (cell == cells.end())
            {
                continue;
            }
            for (const auto& lanes : cell->second)
            {
                // the error estimates of 8 records at once
                const auto offsets = queryPosition - lanes.positions;
                // a record in front of the point (it lies behind the record's surface) doesn't apply
                const auto inFront = dot(offsets, lanes.normals + queryNormal)
                    < Float8(-Two<Float>() * BehindTolerance) * lanes.radii;
                const auto normalErrors =
                    vectorization::sqrt(max(Zero<Float8>(), One<Float8>() - dot(lanes.normals, queryNormal)));
                const auto errors = length(offsets) / lanes.radii + Float8(NormalWeight) * normalErrors;
                auto valid = isNegative(andnot(inFront, errors < Float8(accuracy)));
                if (valid == 0)
                {
                    continue;
                }
                const auto weights = reciprocal(max(errors, Float8(LeastError))) - Float8(inverseAccuracy);
                for (auto lane = Zero<ASizeT>(); valid != 0; ++lane, valid >>= 1)
                {
                    if ((valid & 1) == 0)
                    {
                        continue;
                    }
                    const auto& record = setRecords[lanes.indices[lane]];
                    const auto weight = weights[lane];
                    const auto recordContext = record.context - first;
                    sums[recordContext] =
                        multiplyAdd(record.irradiance.data, spectral::SpectralVector(weight), sums[recordContext]);
                    summed |= One<UInt_32>() << recordContext;
                    weightSum += weight;
                }
            }
        }
        if (!(weightSum > Zero<Float>()))
        {
            return Zero<Float>();
        }
        // the other contexts' sums at this context's wavelengths
        const auto own = context - first;
        auto sum = sums[own];
        for (auto i = Zero<ASizeT>(); i < contextsPerSet; ++i)
        {
            if (i != own && (summed & (One<UInt_32>() << i)) != Zero<UInt_32>())
            {
                const auto steps =
                    (contexts[context].heroLambda - contexts[first + i].heroLambda) / spectral::DELTA_LAMBDA;
                sum += spectral::shiftWavelengths(spectral::Spectrum{sums[i]}, steps).data;
            }
        }
        irradiance = spectral::Spectrum{sum * spectral::SpectralVector(reciprocal(weightSum))};
        return weightSum * accuracy;
    }

    void IrradianceCache::clampByNeighbours(std::vector<IrradianceRecord>& setRecords, const ASizeT first)
    {
        // the records' points and radii component-wise in blocks of 8: R_i is the least R_j + |x_i - x_j| over all
        // records j (itself among them), 8 neighbours per step. The lanes beyond the records have a radius that never
        // is the least.
        constexpr auto Lanes = Float3x8::SIZE_SOA;
        const auto blockCount = (setRecords.size() + Lanes - One<ASizeT>()) / Lanes;
        auto positions = std::vector<Float3x8, AlignedAllocator<Float3x8>>(blockCount);
        auto blockRadii = std::vector<Float8, AlignedAllocator<Float8>>(blockCount);
        for (auto block = Zero<ASizeT>(); block < blockCount; ++block)
        {
            Float3 lanePositions[Lanes];
            blockRadii[block] = Float8(std::numeric_limits<Float>::max());
            for (auto lane = Zero<ASizeT>(); lane < Lanes; ++lane)
            {
                if (const auto index = block * Lanes + lane; index < setRecords.size())
                {
                    lanePositions[lane] = convert<Float3>(setRecords[index].position);
                    blockRadii[block][lane] = setRecords[index].radius;
                }
            }
            positions[block] = Float3x8(lanePositions);
        }

        auto radii = std::vector<Float>(setRecords.size());
#pragma omp parallel for schedule(dynamic, 64)
        for (int i = 0; i < static_cast<int>(setRecords.size()); ++i)
        {
            const auto& record = setRecords[static_cast<ASizeT>(i)];
            const auto position = Float3x8(convert<Float3>(record.position));
            auto reach = Float8(record.radius);
            // a record of an earlier frame takes the new ones only: the others have clamped it
            const auto firstBlock = static_cast<ASizeT>(i) < first ? first / Lanes : Zero<ASizeT>();
            for (auto block = firstBlock; block < blockCount; ++block)
            {
                reach = min(reach, blockRadii[block] + distance(position, positions[block]));
            }
            radii[static_cast<ASizeT>(i)] = min(reach);
        }
        for (auto i = Zero<ASizeT>(); i < setRecords.size(); ++i)
        {
            setRecords[i].radius = radii[i];
        }
    }

    void IrradianceCache::place(Level& level, const IrradianceRecord& record, const ASizeT index) const
    {
        const auto validity = Float4(accuracy * record.validRadius());
        const auto lower = convert<Int4>(floor((record.position - validity) / Float4(level.cellSize)));
        const auto upper = convert<Int4>(floor((record.position + validity) / Float4(level.cellSize)));
        for (auto cz = z(lower); cz <= z(upper); ++cz)
        {
            for (auto cy = y(lower); cy <= y(upper); ++cy)
            {
                for (auto cx = x(lower); cx <= x(upper); ++cx)
                {
                    auto& cell = level.cells[cellKey(Int4(cx, cy, cz, 0))];
                    if (cell.empty() || cell.back().count == RecordLanes::Size)
                    {
                        cell.emplace_back();
                    }
                    auto& lanes = cell.back();
                    lanes.indices[lanes.count++] = static_cast<UInt_32>(index);
                }
            }
        }
    }

    void IrradianceCache::addLevel(const std::vector<std::vector<IrradianceRecord>>& levelRecords, const bool merge)
    {
        // the cells of a grid a record merges into, per its validity radius, at most
        constexpr auto MergedCellSizes = static_cast<Float>(4);

        for (auto set = Zero<ASizeT>(); set < records.size(); ++set)
        {
            auto& setRecords = records[set];
            const auto first = setRecords.size();
            for (const auto& record : levelRecords[set])
            {
                if (record.radius > Zero<Float>())
                {
                    assert(record.context / contextsPerSet == set);
                    setRecords.push_back(record);
                }
            }
            if (setRecords.size() == first)
            {
                continue;
            }
            // the radii only shrink: the cells of the earlier levels still hold every record that reaches into them,
            // and read their radii again
            clampByNeighbours(setRecords, merge ? first : Zero<ASizeT>());
            // with merge: the new records into the earlier grids that fit them (the finest such), as far as there are
            auto unplaced = std::vector<ASizeT>();
            for (auto index = first; index < setRecords.size(); ++index)
            {
                Level* fitting = nullptr;
                if (merge)
                {
                    const auto validity = accuracy * setRecords[index].validRadius();
                    for (auto& earlier : levels[set])
                    {
                        if (earlier.cellSize >= validity && earlier.cellSize <= MergedCellSizes * validity
                            && (!fitting || earlier.cellSize < fitting->cellSize))
                        {
                            fitting = &earlier;
                        }
                    }
                }
                if (fitting)
                {
                    place(*fitting, setRecords[index], index);
                }
                else
                {
                    unplaced.push_back(index);
                }
            }
            for (auto& earlier : levels[set])
            {
                for (auto& cell : earlier.cells | std::views::values)
                {
                    for (auto& lanes : cell)
                    {
                        lanes.read(setRecords);
                    }
                }
            }
            if (unplaced.empty())
            {
                continue;
            }
            auto cellSize = Zero<Float>();
            for (const auto index : unplaced)
            {
                cellSize = max(cellSize, accuracy * setRecords[index].validRadius());
            }
            auto level = Level{cellSize, {}};
            for (const auto index : unplaced)
            {
                place(level, setRecords[index], index);
            }
            for (auto& cell : level.cells | std::views::values)
            {
                for (auto& lanes : cell)
                {
                    lanes.read(setRecords);
                }
            }
            levels[set].push_back(std::move(level));
        }
    }
}
