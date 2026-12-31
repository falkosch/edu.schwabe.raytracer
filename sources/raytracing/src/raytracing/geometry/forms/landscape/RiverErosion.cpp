#include "raytracing/geometry/forms/landscape/RiverErosion.h"
#include "../../../../stdafx.h"

#include <algorithm>
#include <array>
#include <queue>
#include <tuple>
#include <utility>

namespace raytracer
{
    namespace
    {
        constexpr auto Lanes = static_cast<int>(Float8::SIZE);

        // How fast lakes silt up: of a lake's depth, 1 / (1 + this times the strength) is left after a step
        constexpr auto Silting = static_cast<Float>(2);

        // The rows that one thread looks for passes in at once
        constexpr int RowsPerBlock = 32;

        [[nodiscard]] Float8 laneNumbers() noexcept
        {
            return Float8(Float4(0, 1, 2, 3), Float4(4, 5, 6, 7));
        }

        [[nodiscard]] Int8 laneIndices() noexcept
        {
            return convert<Int8>(laneNumbers());
        }

        // Per lane, the first where the mask is set, else the second
        [[nodiscard]] Int8 chosen(const Int8& mask, const Int8& a, const Int8& b) noexcept
        {
            return b ^ ((a ^ b) & mask);
        }

        // From a point to its eight neighbours
        [[nodiscard]] std::array<Int, 8> neighbourOffsets(const ASizeT stride) noexcept
        {
            const auto row = static_cast<Int>(stride);
            return {-row - 1, -row, -row + 1, -1, 1, row - 1, row, row + 1};
        }
    }

    RiverErosion::RiverErosion(const HeightGrid& grid)
        : columns(grid.getColumns()), rows(grid.getRows()), stride(grid.getStride()),
          cellArea(x(grid.getSpacing()) * y(grid.getSpacing())),
          seaDistance(
              min(x(grid.getSpacing()) * static_cast<Float>(columns - One<ASizeT>()),
                  y(grid.getSpacing()) * static_cast<Float>(rows - One<ASizeT>())) / static_cast<Float>(4)
          ),
          receivers(rows * stride), ends(rows * stride), leaps(rows * stride), basins(rows * stride),
          donors(rows * stride), areas(rows * stride)
    {
        order.reserve(rows * stride);
    }

    void RiverErosion::step(
        HeightGrid& grid, const HeightGrid& uplift, const Float time, const Float strength, const Float steepest
    )
    {
        // the rise comes first, so that the water of the first step has a way to find
        rise(grid, uplift, time);
        findReceivers(grid);
        if (findLakes())
        {
            drainLakes(findPasses(grid));
            siltUp(grid, One<Float>() - One<Float>() / (One<Float>() + Silting * strength));
        }
        sortDownstream();
        sumAreas();
        wearDown(grid, strength, steepest);
    }

    void RiverErosion::rise(HeightGrid& grid, const HeightGrid& uplift, const Float time) const
    {
        auto* const heights = grid.getHeights().data();
        const auto* const uplifts = uplift.getHeights().data();
        const auto count = static_cast<int>(receivers.size());
#pragma omp parallel for
        for (auto first = 0; first < count; first += Lanes)
        {
            store(Float8(heights + first) + Float8(time) * Float8(uplifts + first), heights + first);
        }
    }

    void RiverErosion::findReceivers(const HeightGrid& grid)
    {
        const auto* const heights = grid.getHeights().data();
        const auto* const xs = grid.getXs().data();
        const auto* const zs = grid.getZs().data();
        const auto neighbours = neighbourOffsets(stride);
        const auto lastColumn = Float8(static_cast<Float>(columns - One<ASizeT>()));
#pragma omp parallel for
        for (auto j = 0; j < static_cast<int>(rows); ++j)
        {
            const auto side = j == 0 || j == static_cast<int>(rows) - 1;
            for (auto i = Zero<ASizeT>(); i < stride; i += Float8::SIZE)
            {
                const auto first = static_cast<ASizeT>(j) * stride + i;
                const auto own = Int8(static_cast<Int>(first)) + laneIndices();
                auto receiver = own;
                if (!side)
                {
                    const auto here = Float8(heights + first);
                    const auto hereX = Float8(xs + first);
                    const auto hereZ = Float8(zs + first);
                    auto steepest = Zero<Float8>();
                    for (const auto offset : neighbours)
                    {
                        const auto neighbour = own + Int8(offset);
                        const auto along = gather(xs, neighbour) - hereX;
                        const auto down = gather(zs, neighbour) - hereZ;
                        const auto slope = (here - gather(heights, neighbour)) / sqrt(along * along + down * down);
                        const auto steeper = slope > steepest;
                        steepest = select(steeper, slope, steepest);
                        receiver = chosen(steeper, neighbour, receiver);
                    }
                    const auto column = Float8(static_cast<Float>(i)) + laneNumbers();
                    receiver = chosen((column > Zero<Float8>()) & (column < lastColumn), receiver, own);
                }
                store(receiver, receivers.data() + first);
            }
        }
    }

    bool RiverErosion::findLakes()
    {
        lakes.clear();
        for (auto j = One<ASizeT>(); j + One<ASizeT>() < rows; ++j)
        {
            for (auto at = j * stride + One<ASizeT>(); at < j * stride + columns - One<ASizeT>(); ++at)
            {
                if (receivers[at] == static_cast<Int>(at))
                {
                    lakes.push_back(static_cast<Int>(at));
                }
            }
        }
        if (lakes.empty())
        {
            return false;
        }

        // the ends by leaps that double: 8 points at a time and by all threads, which walks downstream aren't
        const auto count = static_cast<int>(receivers.size());
        ends = receivers;
        for (auto leaping = true; leaping;)
        {
            auto moved = 0;
#pragma omp parallel for reduction(| : moved)
            for (auto first = 0; first < count; first += Lanes)
            {
                const auto next = Int8(ends.data() + first);
                const auto after = gather(ends.data(), next);
                moved |= anyTrue(after != next) ? 1 : 0;
                store(after, leaps.data() + first);
            }
            std::swap(ends, leaps);
            leaping = moved != 0;
        }

        // the ends' numbers, then every point's by its end
        auto& numbers = leaps;
        std::ranges::fill(numbers, Zero<Int>());
        for (auto lake = Zero<ASizeT>(); lake < lakes.size(); ++lake)
        {
            numbers[static_cast<ASizeT>(lakes[lake])] = static_cast<Int>(lake) + One<Int>();
        }
#pragma omp parallel for
        for (auto first = 0; first < count; first += Lanes)
        {
            store(gather(numbers.data(), Int8(ends.data() + first)), basins.data() + first);
        }
        return true;
    }

    std::vector<RiverErosion::Pass> RiverErosion::findPasses(const HeightGrid& grid) const
    {
        const auto* const heights = grid.getHeights().data();
        const auto neighbours = neighbourOffsets(stride);
        const auto innerRows = static_cast<int>(rows) - 2;
        const auto blockCount = (innerRows + RowsPerBlock - 1) / RowsPerBlock;
        std::vector<std::vector<Pass>> found(static_cast<ASizeT>(blockCount));
#pragma omp parallel for schedule(dynamic, 1)
        for (auto block = 0; block < blockCount; ++block)
        {
            auto& passes = found[static_cast<ASizeT>(block)];
            const auto end = std::min((block + 1) * RowsPerBlock, innerRows);
            for (auto j = block * RowsPerBlock + 1; j <= end; ++j)
            {
                for (auto i = Zero<ASizeT>(); i < stride; i += Float8::SIZE)
                {
                    const auto first = static_cast<ASizeT>(j) * stride + i;
                    const auto own = Int8(static_cast<Int>(first)) + laneIndices();
                    const auto basin = Int8(basins.data() + first);
                    // points of lakes only (those at the sides and past the columns are none): most of 8 points have no
                    // neighbour in another tree
                    const auto inLake = basin != Zero<Int8>();
                    if (!anyTrue(inLake))
                    {
                        continue;
                    }
                    for (const auto offset : neighbours)
                    {
                        const auto other = gather(basins.data(), chosen(inLake, own + Int8(offset), own)) != basin;
                        for (auto bits = static_cast<UInt_32>(isNegative(other)); bits != Zero<UInt_32>();
                             bits &= bits - One<UInt_32>())
                        {
                            const auto far = static_cast<Int>(first) + static_cast<Int>(std::countr_zero(bits));
                            const auto near = far + offset;
                            passes.push_back({max(heights[far], heights[near]), far, near});
                        }
                    }
                }
            }
            // of the passes between two trees the lowest alone: a tenth of them
            const auto key = [this](const Pass& pass)
            {
                return std::tuple(
                    basins[static_cast<ASizeT>(pass.far)], basins[static_cast<ASizeT>(pass.near)], pass.height,
                    pass.far, pass.near
                );
            };
            std::ranges::sort(passes, {}, key);
            const auto [first, last] = std::ranges::unique(passes, [&](const Pass& a, const Pass& b)
            {
                return std::get<0>(key(a)) == std::get<0>(key(b)) && std::get<1>(key(a)) == std::get<1>(key(b));
            });
            passes.erase(first, last);
        }
        std::vector<Pass> all;
        for (const auto& passes : found)
        {
            all.insert(all.end(), passes.begin(), passes.end());
        }
        return all;
    }

    void RiverErosion::drainLakes(const std::vector<Pass>& passes)
    {
        // the passes by the tree on their near side
        const auto count = static_cast<UInt_32>(passes.size());
        std::vector<UInt_32> firsts(lakes.size() + Two<ASizeT>());
        const auto nearBasin = [&](const UInt_32 pass)
        {
            return static_cast<ASizeT>(basins[static_cast<ASizeT>(passes[pass].near)]);
        };
        for (auto pass = Zero<UInt_32>(); pass < count; ++pass)
        {
            ++firsts[nearBasin(pass) + One<ASizeT>()];
        }
        for (auto basin = One<ASizeT>(); basin < firsts.size(); ++basin)
        {
            firsts[basin] += firsts[basin - One<ASizeT>()];
        }
        std::vector<UInt_32> byNear(count);
        {
            auto next = firsts;
            for (auto pass = Zero<UInt_32>(); pass < count; ++pass)
            {
                byNear[next[nearBasin(pass)]++] = pass;
            }
        }

        // from the sides inwards, always over the lowest pass that leads on: the lake behind it runs over there
        const auto higher = [&passes](const UInt_32 a, const UInt_32 b)
        {
            return passes[a].height > passes[b].height || (passes[a].height == passes[b].height && a > b);
        };
        std::priority_queue<UInt_32, std::vector<UInt_32>, decltype(higher)> open(higher);
        std::vector<char> drained(lakes.size() + One<ASizeT>());
        levels.assign(lakes.size() + One<ASizeT>(), Zero<Float>());
        const auto reach = [&](const ASizeT basin)
        {
            drained[basin] = 1;
            for (auto entry = firsts[basin]; entry < firsts[basin + One<ASizeT>()]; ++entry)
            {
                if (!drained[static_cast<ASizeT>(basins[static_cast<ASizeT>(passes[byNear[entry]].far)])])
                {
                    open.push(byNear[entry]);
                }
            }
        };
        reach(Zero<ASizeT>());
        while (!open.empty())
        {
            const auto& pass = passes[open.top()];
            open.pop();
            if (const auto lake = static_cast<ASizeT>(basins[static_cast<ASizeT>(pass.far)]); !drained[lake])
            {
                receivers[static_cast<ASizeT>(lakes[lake - One<ASizeT>()])] = pass.near;
                // (no lower than the lake it runs to: they are one then)
                const auto near = static_cast<ASizeT>(basins[static_cast<ASizeT>(pass.near)]);
                levels[lake] = near == Zero<ASizeT>() ? pass.height : max(pass.height, levels[near]);
                reach(lake);
            }
        }
        // (nothing reaches the points of the tree 0 from above)
        levels[0] = std::numeric_limits<Float>::lowest();
    }

    void RiverErosion::siltUp(HeightGrid& grid, const Float share) const
    {
        auto* const heights = grid.getHeights().data();
        const auto count = static_cast<int>(receivers.size());
#pragma omp parallel for
        for (auto first = 0; first < count; first += Lanes)
        {
            const auto here = Float8(heights + first);
            const auto depth = max(gather(levels.data(), Int8(basins.data() + first)) - here, Zero<Float8>());
            store(here + Float8(share) * depth, heights + first);
        }
    }

    void RiverErosion::sortDownstream()
    {
        std::ranges::fill(donors, Zero<UInt_32>());
        const auto count = static_cast<UInt_32>(receivers.size());
        for (auto at = Zero<UInt_32>(); at < count; ++at)
        {
            const auto next = static_cast<UInt_32>(receivers[at]);
            donors[next] += next != at ? One<UInt_32>() : Zero<UInt_32>();
        }
        // from each spring down as far as every tributary has come in
        constexpr auto Sorted = ~0u;
        order.clear();
        for (auto spring = Zero<UInt_32>(); spring < count; ++spring)
        {
            for (auto at = spring; donors[at] == Zero<UInt_32>();)
            {
                order.push_back(at);
                donors[at] = Sorted;
                if (const auto next = static_cast<UInt_32>(receivers[at]); next != at)
                {
                    --donors[next];
                    at = next;
                }
            }
        }
    }

    void RiverErosion::sumAreas()
    {
        std::ranges::fill(areas, cellArea);
        for (const auto at : order)
        {
            if (const auto next = static_cast<UInt_32>(receivers[at]); next != at)
            {
                areas[next] += areas[at];
            }
        }
    }

    void RiverErosion::wearDown(HeightGrid& grid, const Float strength, const Float steepest) const
    {
        // from the mouths up, each point's height by the new one of where its water runs to
        auto& heights = grid.getHeights();
        const auto& xs = grid.getXs();
        const auto& zs = grid.getZs();
        for (auto entry = order.size(); entry-- > Zero<ASizeT>();)
        {
            const auto at = order[entry];
            const auto next = static_cast<UInt_32>(receivers[at]);
            const auto mouth = next == at;
            const auto below = mouth ? Zero<Float>() : heights[next];
            // (a lake's floor lies below where it runs over: nothing wears it down)
            if (below >= heights[at])
            {
                continue;
            }
            const auto distance = mouth ? seaDistance : length(Float2(xs[at] - xs[next], zs[at] - zs[next]));
            const auto wear = strength * vectorization::sqrt(areas[at]) / distance;
            const auto worn = (heights[at] + wear * below) / (One<Float>() + wear);
            heights[at] = mouth ? worn : min(worn, below + steepest * distance);
        }
    }
}
