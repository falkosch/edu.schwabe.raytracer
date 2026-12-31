#include "scenemodel/WoodShelter.h"
#include "../stdafx.h"

#include <algorithm>
#include <array>
#include <bit>
#include <limits>
#include <numeric>

namespace scenemodel
{
    namespace
    {
        // From so many heights within the wood on, its edge doesn't count any more: there the edge's share is below
        // 0.4 % for every spacing. (The package has a constant for it, whose value its pages don't give)
        constexpr auto DeepWithin = static_cast<Float>(9);
        constexpr auto OpenLand = static_cast<Float>(10);

        // Trees within so many heights say how far apart they stand, in a circle
        constexpr auto Neighbourhood = static_cast<Float>(1.5);
        // The strip upwind of a tree in which others shelter it, to each side, and the free length in it that is a gap,
        // in spacings: by chance, trees leave one of three in one of a hundred places
        constexpr auto HalfStrip = static_cast<Float>(0.75);
        constexpr auto LeastGap = static_cast<Float>(3);
        // A tree shelters those up to twice as high
        constexpr auto Sheltering = static_cast<Float>(0.5);

        constexpr ASizeT Lanes = Float8::SIZE;
    }

    Float edgeGapFactor(const Float spacing, const Float toEdge, const Float gap) noexcept
    {
        const auto apart = clamp(spacing, static_cast<Float>(0.075), static_cast<Float>(0.45));
        const auto deep = static_cast<Float>(2.7193) * apart - static_cast<Float>(0.061);
        const auto atEdge = static_cast<Float>(0.9701) - static_cast<Float>(1.273) * apart;
        const auto perHeight = static_cast<Float>(1.1127) * apart + static_cast<Float>(0.0311);
        const auto within = atEdge * vectorization::pow(perHeight, DeepWithin);
        const auto here = atEdge * vectorization::pow(perHeight, clamp(toEdge, Zero<Float>(), DeepWithin));
        const auto open = vectorization::pow(
            clamp(gap, Zero<Float>(), OpenLand) / OpenLand, static_cast<Float>(0.3467)
        );
        return (deep + within + (here - within) * open) / (deep + within);
    }

    WoodShelter::WoodShelter(const std::span<const Tree> treesIn, const Float2& size, const Float from)
        : halfSize(size * Half<Float2>())
    {
        const auto angle = from * Pi<Float>() / static_cast<Float>(180);
        upwindWay = Float2(vectorization::sin(angle), -vectorization::cos(angle));
        acrossWay = Float2(-y(upwindWay), x(upwindWay));
        const auto count = treesIn.size();
        std::vector<Float> across(count);
        std::ranges::transform(treesIn, across.begin(), [this](const Tree& tree) { return dot(tree.foot, acrossWay); });
        trees.resize(count);
        std::iota(trees.begin(), trees.end(), Zero<ASizeT>());
        std::ranges::sort(trees, [&across](const ASizeT a, const ASizeT b)
        {
            return across[a] != across[b] ? across[a] < across[b] : a < b;
        });
        places.resize(count);
        for (auto first = Zero<ASizeT>(); first < count; first += Lanes)
        {
            // (the lanes without a tree have no height)
            auto& block = blocks.emplace_back();
            block.across = Float8(std::numeric_limits<Float>::infinity());
            block.upwind = Zero<Float8>();
            block.heights = Zero<Float8>();
            const auto last = min(first + Lanes, count);
            for (auto place = first; place < last; ++place)
            {
                const auto& tree = treesIn[trees[place]];
                places[trees[place]] = place;
                block.across[place - first] = across[trees[place]];
                block.upwind[place - first] = dot(tree.foot, upwindWay);
                block.heights[place - first] = tree.height;
            }
            lasts.push_back(across[trees[last - One<ASizeT>()]]);
        }

        spacings.resize(count);
#pragma omp parallel for schedule(dynamic, 256) if (count > 1024)
        for (auto index = 0; index < static_cast<int>(count); ++index)
        {
            const auto place = places[static_cast<ASizeT>(index)];
            const auto& own = blocks[place / Lanes];
            const auto lane = place % Lanes;
            const auto radius = Neighbourhood * own.heights[lane];
            // (in a wood planted in rows, rounding would tell on which side of a line the trees on it stand)
            const auto margin = Float8(static_cast<Float>(1e-3) * radius);
            const auto reach = radius + margin[Zero<ASizeT>()];
            const auto [first, last] = blocksWithin(own.across[lane] - reach, own.across[lane] + reach);
            // twice those of the fuller half (upwind, downwind or to a side): at an edge the other one is empty
            std::array<int, 4> halves{};
            for (auto block = first; block < last; ++block)
            {
                const auto& each = blocks[block];
                const auto aside = each.across - Float8(own.across[lane]);
                const auto ahead = each.upwind - Float8(own.upwind[lane]);
                const auto within = (sqr(aside) + sqr(ahead) <= Float8(sqr(reach))) & (each.heights > Zero<Float8>());
                const auto counted = [&within](const auto& mask)
                {
                    return std::popcount(static_cast<unsigned>(isNegative(within & mask)));
                };
                halves[0] += counted(aside > margin);
                halves[1] += counted(aside < -margin);
                halves[2] += counted(ahead > margin);
                halves[3] += counted(ahead < -margin);
            }
            const auto around = Two<Float>() * static_cast<Float>(std::ranges::max(halves)) + One<Float>();
            spacings[static_cast<ASizeT>(index)] = radius * std::sqrt(Pi<Float>() / around);
        }
    }

    std::pair<ASizeT, ASizeT>
    WoodShelter::blocksWithin(const Float lowest, const Float highest) const noexcept
    {
        const auto first = std::ranges::lower_bound(lasts, lowest);
        const auto last = std::ranges::lower_bound(first, lasts.end(), highest);
        const auto end = last == lasts.end() ? last : last + 1;
        return {
            static_cast<ASizeT>(first - lasts.begin()), static_cast<ASizeT>(end - lasts.begin())
        };
    }

    std::vector<ASizeT> WoodShelter::upwindFirst() const
    {
        std::vector<ASizeT> order(trees.size());
        std::iota(order.begin(), order.end(), Zero<ASizeT>());
        const auto upwind = [this](const ASizeT tree)
        {
            return blocks[places[tree] / Lanes].upwind[places[tree] % Lanes];
        };
        std::ranges::sort(order, [&upwind](const ASizeT a, const ASizeT b)
        {
            const auto ofA = upwind(a);
            const auto ofB = upwind(b);
            return ofA != ofB ? ofA > ofB : a < b;
        });
        return order;
    }

    Float WoodShelter::windAt(const ASizeT tree) const
    {
        const auto place = places[tree];
        const auto& own = blocks[place / Lanes];
        const auto lane = place % Lanes;
        const auto height = own.heights[lane];
        if (!(height > Zero<Float>()))
        {
            return One<Float>();
        }
        const auto across = own.across[lane];
        const auto upwind = own.upwind[lane];
        const auto halfStrip = HalfStrip * spacings[tree];
        const auto reach = (DeepWithin + OpenLand) * height;
        // how far upwind those stand that shelter it
        std::vector<Float> ahead;
        const auto [first, last] = blocksWithin(across - halfStrip, across + halfStrip);
        for (auto block = first; block < last; ++block)
        {
            const auto& each = blocks[block];
            const auto offsets = each.upwind - Float8(upwind);
            const auto shelters = (abs(each.across - Float8(across)) <= Float8(halfStrip))
                & (offsets > Zero<Float8>()) & (offsets <= Float8(reach))
                & (each.heights >= Float8(Sheltering * height));
            for (auto bits = static_cast<unsigned>(isNegative(shelters)); bits != 0; bits &= bits - 1)
            {
                ahead.push_back(offsets[static_cast<ASizeT>(std::countr_zero(bits))]);
            }
        }
        std::ranges::sort(ahead);
        // to the landscape's edge, where the wood goes on
        const auto foot = upwindWay * Float2(upwind) + acrossWay * Float2(across);
        const auto toBorder = [](const Float at, const Float way, const Float half)
        {
            return way != Zero<Float>() ? (half - at * (way > Zero<Float>() ? One<Float>() : NegativeOne<Float>()))
                                              / std::abs(way)
                                        : std::numeric_limits<Float>::max();
        };
        const auto border = max(
            min(toBorder(x(foot), x(upwindWay), x(halfSize)), toBorder(y(foot), y(upwindWay), y(halfSize))),
            Zero<Float>()
        );
        ahead.push_back(min(border, reach));

        auto toEdge = Zero<Float>();
        for (const auto next : ahead)
        {
            if (toEdge >= DeepWithin * height)
            {
                break;
            }
            if (const auto free = next - toEdge; free > LeastGap * spacings[tree])
            {
                return std::sqrt(edgeGapFactor(
                    spacings[tree] / height, toEdge / height, (free - spacings[tree]) / height
                ));
            }
            toEdge = next;
        }
        return One<Float>();
    }

    void WoodShelter::remove(const ASizeT tree) noexcept
    {
        blocks[places[tree] / Lanes].heights[places[tree] % Lanes] = Zero<Float>();
    }
}
