#include "raytracing/geometry/forms/landscape/RiverErosion.h"
#include "../../../../stdafx.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <functional>
#include <iterator>
#include <numeric>
#include <tuple>
#include <utility>

namespace raytracer
{
    namespace
    {
        constexpr auto Lanes = static_cast<int>(Float8::SIZE);

        // How fast lakes silt up: of a lake's depth, 1 / (1 + this times the strength) is left after a step
        constexpr auto Silting = static_cast<Float>(2);

        // The rows that one thread works on at once
        constexpr int RowsPerBlock = 32;

        // The entry of a table that holds no pass
        constexpr auto NoTrees = ~UInt_64{};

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
          order(rows * stride), branchOf(rows * stride), drained(rows * stride)
    {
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
            findPasses(grid);
            drainLakes();
            siltUp(grid, One<Float>() - One<Float>() / (One<Float>() + Silting * strength));
        }
        sortUpstream();
        sumDrained();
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

    void RiverErosion::findPasses(const HeightGrid& grid)
    {
        const auto* const heights = grid.getHeights().data();
        const auto neighbours = neighbourOffsets(stride);
        const auto innerRows = static_cast<int>(rows) - 2;
        const auto blockCount = (innerRows + RowsPerBlock - 1) / RowsPerBlock;
        lowestPasses.resize(static_cast<ASizeT>(blockCount));
        std::vector<const std::vector<LowestPasses::Entry>*> found(static_cast<ASizeT>(blockCount));
#pragma omp parallel for schedule(dynamic, 1)
        for (auto block = 0; block < blockCount; ++block)
        {
            // (of the passes between two trees the lowest alone: a tenth of them)
            auto& lowest = lowestPasses[static_cast<ASizeT>(block)];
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
                        const auto other = gather(basins.data(), chosen(inLake, own + Int8(offset), own));
                        for (auto bits = static_cast<UInt_32>(isNegative(other != basin)); bits != Zero<UInt_32>();
                             bits &= bits - One<UInt_32>())
                        {
                            const auto far = static_cast<Int>(first) + static_cast<Int>(std::countr_zero(bits));
                            const auto near = far + offset;
                            lowest.add(basins[far], basins[near], {max(heights[far], heights[near]), far, near});
                        }
                    }
                }
            }
            found[static_cast<ASizeT>(block)] = &lowest.takeSorted();
        }
        passes.clear();
        for (const auto* const ofBlock : found)
        {
            std::ranges::transform(*ofBlock, std::back_inserter(passes), &LowestPasses::Entry::pass);
        }
    }

    RiverErosion::LowestPasses::LowestPasses() : entries(256, Entry{NoTrees, {}}) {}

    RiverErosion::LowestPasses::Entry&
    RiverErosion::LowestPasses::find(std::vector<Entry>& table, const UInt_64 trees) noexcept
    {
        const auto mask = table.size() - One<ASizeT>();
        auto at = static_cast<ASizeT>((trees * 0x9E3779B97F4A7C15ull) >> 32) & mask;
        while (table[at].trees != trees && table[at].trees != NoTrees)
        {
            at = (at + One<ASizeT>()) & mask;
        }
        return table[at];
    }

    void RiverErosion::LowestPasses::add(const Int farTree, const Int nearTree, const Pass& pass)
    {
        const auto trees = (static_cast<UInt_64>(static_cast<UInt_32>(farTree)) << 32) | static_cast<UInt_32>(nearTree);
        auto& entry = find(entries, trees);
        if (entry.trees == trees)
        {
            if (pass.isBefore(entry.pass))
            {
                entry.pass = pass;
            }
            return;
        }
        entry = {trees, pass};
        // (at most half full, or the search for a free entry gets long)
        if (Two<ASizeT>() * ++count > entries.size())
        {
            std::vector<Entry> larger(Two<ASizeT>() * entries.size(), Entry{NoTrees, {}});
            for (const auto& held : entries)
            {
                if (held.trees != NoTrees)
                {
                    find(larger, held.trees) = held;
                }
            }
            entries.swap(larger);
        }
    }

    const std::vector<RiverErosion::LowestPasses::Entry>& RiverErosion::LowestPasses::takeSorted()
    {
        kept.clear();
        std::ranges::copy_if(entries, std::back_inserter(kept), [](const Entry& entry)
        {
            return entry.trees != NoTrees;
        });
        std::ranges::sort(kept, {}, &Entry::trees);
        std::ranges::fill(entries, Entry{NoTrees, {}});
        count = Zero<ASizeT>();
        return kept;
    }

    void RiverErosion::drainLakes()
    {
        // the passes by the tree on their near side
        const auto count = static_cast<UInt_32>(passes.size());
        auto& firsts = firstPasses;
        firsts.assign(lakes.size() + Two<ASizeT>(), Zero<UInt_32>());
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
        auto& byNear = passesByTree;
        byNear.resize(count);
        {
            auto next = firsts;
            for (auto pass = Zero<UInt_32>(); pass < count; ++pass)
            {
                byNear[next[nearBasin(pass)]++] = pass;
            }
        }

        // from the sides inwards, always over the lowest pass that leads on: the lake behind it runs over there
        // (the heights and the passes' numbers, compared in this order)
        auto& open = openPasses;
        open.clear();
        std::vector<char> runsOver(lakes.size() + One<ASizeT>());
        levels.assign(lakes.size() + One<ASizeT>(), Zero<Float>());
        const auto reach = [&](const ASizeT basin)
        {
            runsOver[basin] = 1;
            for (auto entry = firsts[basin]; entry < firsts[basin + One<ASizeT>()]; ++entry)
            {
                const auto& pass = passes[byNear[entry]];
                if (!runsOver[static_cast<ASizeT>(basins[static_cast<ASizeT>(pass.far)])])
                {
                    open.emplace_back(pass.height, byNear[entry]);
                    std::ranges::push_heap(open, std::greater<>());
                }
            }
        };
        reach(Zero<ASizeT>());
        while (!open.empty())
        {
            std::ranges::pop_heap(open, std::greater<>());
            const auto& pass = passes[open.back().second];
            open.pop_back();
            if (const auto lake = static_cast<ASizeT>(basins[static_cast<ASizeT>(pass.far)]); !runsOver[lake])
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

    void RiverErosion::sortUpstream()
    {
        // Each block of rows on its own: its points by the branches they belong to, found from the points whose water
        // leaves the block (or ends) up along those whose water runs to them. 1024 cells: 1.4 ms by 32 threads, where
        // the walks downstream over the whole grid took 13 by one
        const auto blockCount = (static_cast<int>(rows) + RowsPerBlock - 1) / RowsPerBlock;
        std::vector<std::vector<Branch>> found(static_cast<ASizeT>(blockCount));
#pragma omp parallel for schedule(dynamic, 1)
        for (auto block = 0; block < blockCount; ++block)
        {
            constexpr Int None = -1;
            const auto begin = static_cast<UInt_32>(static_cast<ASizeT>(block * RowsPerBlock) * stride);
            const auto end = static_cast<UInt_32>(
                min(static_cast<ASizeT>((block + 1) * RowsPerBlock), rows) * stride
            );
            auto& donor = ends;
            auto& next = leaps;
            std::fill(donor.begin() + begin, donor.begin() + end, None);
            auto& ofBlock = found[static_cast<ASizeT>(block)];
            for (auto at = begin; at < end; ++at)
            {
                const auto to = static_cast<UInt_32>(receivers[at]);
                if (to == at || to < begin || to >= end)
                {
                    ofBlock.push_back({at, at});
                    continue;
                }
                next[at] = donor[to];
                donor[to] = static_cast<Int>(at);
            }
            auto filled = begin;
            for (auto index = Zero<UInt_32>(); index < ofBlock.size(); ++index)
            {
                auto& branch = ofBlock[index];
                const auto first = filled;
                order[filled++] = branch.first;
                for (auto read = first; read < filled; ++read)
                {
                    const auto at = order[read];
                    branchOf[at] = index;
                    for (auto from = donor[at]; from != None; from = next[static_cast<ASizeT>(from)])
                    {
                        order[filled++] = static_cast<UInt_32>(from);
                    }
                }
                branch = {first, filled};
            }
        }

        std::vector<UInt_32> firsts(static_cast<ASizeT>(blockCount) + One<ASizeT>());
        for (auto block = Zero<ASizeT>(); block < found.size(); ++block)
        {
            firsts[block + One<ASizeT>()] = firsts[block] + static_cast<UInt_32>(found[block].size());
        }
        const auto count = firsts.back();
        // where each branch's water runs on: the sea's have themselves
        std::vector<UInt_32> into(count);
        std::vector<Branch> all(count);
        const auto pointsPerBlock = static_cast<UInt_32>(static_cast<ASizeT>(RowsPerBlock) * stride);
#pragma omp parallel for schedule(dynamic, 1)
        for (auto block = 0; block < blockCount; ++block)
        {
            const auto& ofBlock = found[static_cast<ASizeT>(block)];
            auto number = firsts[static_cast<ASizeT>(block)];
            for (const auto& branch : ofBlock)
            {
                const auto to = static_cast<UInt_32>(receivers[order[branch.first]]);
                into[number] = firsts[to / pointsPerBlock] + branchOf[to];
                all[number] = branch;
                ++number;
            }
        }

        // how many branches each one's water runs through after it: walks down to a known one and back
        constexpr auto Unknown = ~0u;
        std::vector<UInt_32> ahead(count, Unknown);
        std::vector<UInt_32> walked;
        steps.assign(Two<ASizeT>(), Zero<ASizeT>());
        for (auto start = Zero<UInt_32>(); start < count; ++start)
        {
            auto at = start;
            while (ahead[at] == Unknown && into[at] != at)
            {
                walked.push_back(at);
                at = into[at];
            }
            auto number = ahead[at] == Unknown ? Zero<UInt_32>() : ahead[at];
            ahead[at] = number;
            for (; !walked.empty(); walked.pop_back())
            {
                ahead[walked.back()] = ++number;
            }
            steps.resize(max(steps.size(), static_cast<ASizeT>(ahead[start]) + Two<ASizeT>()));
        }
        for (const auto number : ahead)
        {
            ++steps[static_cast<ASizeT>(number) + One<ASizeT>()];
        }
        std::partial_sum(steps.begin(), steps.end(), steps.begin());
        branches.resize(count);
        auto places = steps;
        for (auto number = Zero<UInt_32>(); number < count; ++number)
        {
            branches[places[ahead[number]]++] = all[number];
        }
    }

    template <typename Function>
    void RiverErosion::forEachBranch(const ASizeT step, const Function& function) const
    {
        // (few of them are done sooner than the threads have started)
        constexpr auto Few = 256;
        constexpr auto AtOnce = 32;
        const auto first = static_cast<int>(steps[step]);
        const auto end = static_cast<int>(steps[step + One<ASizeT>()]);
#pragma omp parallel for schedule(dynamic, AtOnce) if (end - first > Few)
        for (auto index = first; index < end; ++index)
        {
            function(branches[static_cast<ASizeT>(index)]);
        }
    }

    void RiverErosion::sumDrained()
    {
        // (counts: their sums are the same in any order)
        std::ranges::fill(drained, One<UInt_32>());
        for (auto step = steps.size() - One<ASizeT>(); step-- > Zero<ASizeT>();)
        {
            forEachBranch(step, [this](const Branch& branch)
            {
                for (auto entry = branch.end; --entry > branch.first;)
                {
                    const auto at = order[entry];
                    drained[static_cast<ASizeT>(receivers[at])] += drained[at];
                }
                // (other branches may run to the same point)
                const auto at = order[branch.first];
                if (const auto next = static_cast<UInt_32>(receivers[at]); next != at)
                {
                    std::atomic_ref(drained[next]).fetch_add(drained[at], std::memory_order_relaxed);
                }
            });
        }
    }

    void RiverErosion::wearDown(HeightGrid& grid, const Float strength, const Float steepest) const
    {
        // from the mouths up, each point's height by the new one of where its water runs to
        auto& heights = grid.getHeights();
        const auto& xs = grid.getXs();
        const auto& zs = grid.getZs();
        const auto wearAt = [&](const UInt_32 at)
        {
            const auto next = static_cast<UInt_32>(receivers[at]);
            const auto mouth = next == at;
            const auto below = mouth ? Zero<Float>() : heights[next];
            // (a lake's floor lies below where it runs over: nothing wears it down)
            if (below >= heights[at])
            {
                return;
            }
            const auto distance = mouth ? seaDistance : length(Float2(xs[at] - xs[next], zs[at] - zs[next]));
            const auto area = static_cast<Float>(drained[at]) * cellArea;
            const auto wear = strength * vectorization::sqrt(area) / distance;
            const auto worn = (heights[at] + wear * below) / (One<Float>() + wear);
            heights[at] = mouth ? worn : min(worn, below + steepest * distance);
        };
        for (auto step = Zero<ASizeT>(); step + One<ASizeT>() < steps.size(); ++step)
        {
            forEachBranch(step, [&](const Branch& branch)
            {
                std::for_each(order.begin() + branch.first, order.begin() + branch.end, wearAt);
            });
        }
    }
}
