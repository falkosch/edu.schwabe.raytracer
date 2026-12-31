#include "raytracing/geometry/forms/landscape/level_clearings.h"
#include "../../../../stdafx.h"

#include "raytracing/geometry/forms/landscape/outline_distances.h"

#include <algorithm>
#include <limits>
#include <optional>
#include <vector>

namespace raytracer
{
    namespace
    {
        // How much a clearing draws the ground to its height: 1 on the level part, 0 beyond the blend, level at both
        [[nodiscard]] Float8 pull(const Float8& distances, const Float level, const Float blend) noexcept
        {
            const auto beyond = distances - Float8(level);
            // (without a blend, the division gives infinity past the level part and never 0 / 0 before it)
            const auto t = select(
                beyond > Zero<Float8>(),
                min(beyond / Float8(max(blend, std::numeric_limits<Float>::min())), One<Float8>()),
                Zero<Float8>()
            );
            return One<Float8>() - t * t * (Float8(static_cast<Float>(3)) - Two<Float8>() * t);
        }

        // The rows whose points a clearing may reach
        [[nodiscard]] std::pair<int, int>
        reachedRows(const HeightGrid& grid, const LevelClearing& clearing, const Float reach)
        {
            auto least = std::numeric_limits<Float>::max();
            auto most = std::numeric_limits<Float>::lowest();
            for (const auto& corner : clearing.outline)
            {
                least = min(least, y(corner));
                most = max(most, y(corner));
            }
            const auto last = static_cast<Float>(grid.getRows() - One<ASizeT>());
            const auto rowOf = [&](const Float z)
            {
                return clamp(z / y(grid.getSpacing()) + Half<Float>() * last, Zero<Float>(), last);
            };
            // (a row's points lie off its line by less than a step)
            return {
                max(static_cast<int>(rowOf(least - reach)) - 1, 0),
                min(static_cast<int>(rowOf(most + reach)) + 2, static_cast<int>(last))
            };
        }
    }

    std::vector<std::optional<Float>> levelClearings(HeightGrid& grid, const std::span<const LevelClearing> clearings)
    {
        std::vector<std::optional<Float>> heights;
        if (clearings.empty())
        {
            return heights;
        }
        // a facet that a clearing touches has its corners within its longest edge of it: a cell's diagonal, its ends
        // off their places
        const auto diagonal = (One<Float>() + Two<Float>() * HeightGrid::MaxShift) * length(grid.getSpacing());
        const auto* const xs = grid.getXs().data();
        const auto* const zs = grid.getZs().data();
        auto* const heightsOut = grid.getHeights().data();
        // the lanes past the columns lie beyond the last one
        const auto lastX = Float8(xs[grid.getColumns() - One<ASizeT>()]);
        for (const auto& clearing : clearings)
        {
            if (clearing.outline.empty())
            {
                heights.emplace_back();
                continue;
            }
            if (clearing.height)
            {
                heights.push_back(clearing.height);
                continue;
            }
            // the mean of the ground, one row after the other: the same sum with any number of threads
            auto sum = Zero<Float8>();
            auto count = Zero<Float8>();
            const auto [from, to] = reachedRows(grid, clearing, clearing.margin + diagonal);
            for (auto j = from; j <= to; ++j)
            {
                const auto first = static_cast<ASizeT>(j) * grid.getStride();
                for (auto i = first; i < first + grid.getColumns(); i += Float8::SIZE)
                {
                    const auto within = (outlineDistances(clearing.outline, Float8(xs + i), Float8(zs + i))
                            <= Float8(clearing.margin + diagonal))
                        & (Float8(xs + i) <= lastX);
                    sum += select(within, Float8(heightsOut + i), Zero<Float8>());
                    count += select(within, One<Float8>(), Zero<Float8>());
                }
            }
            const auto points = horizontalSum(count);
            heights.push_back(
                points > Zero<Float>() ? std::optional(horizontalSum(sum) / points) : std::nullopt
            );
        }

        std::vector<std::pair<int, int>> rows;
        for (const auto& clearing : clearings)
        {
            rows.push_back(reachedRows(grid, clearing,
                                       clearing.margin + diagonal + max(clearing.blend, Zero<Float>())));
        }
#pragma omp parallel for
        for (auto j = 0; j < static_cast<int>(grid.getRows()); ++j)
        {
            const auto first = static_cast<ASizeT>(j) * grid.getStride();
            for (auto i = first; i < first + grid.getColumns(); i += Float8::SIZE)
            {
                // each clearing's height by its pull per what is left of it, which grows without bound towards its
                // level part: one clearing alone mixes its height and the ground by its pull
                auto sums = Float8(heightsOut + i);
                auto shares = One<Float8>();
                auto lowest = Float8(std::numeric_limits<Float>::max());
                for (auto index = Zero<ASizeT>(); index < clearings.size(); ++index)
                {
                    if (!heights[index] || j < rows[index].first || j > rows[index].second)
                    {
                        continue;
                    }
                    const auto& clearing = clearings[index];
                    const auto height = Float8(*heights[index]);
                    const auto pulled = pull(
                        outlineDistances(clearing.outline, Float8(xs + i), Float8(zs + i)), clearing.margin + diagonal,
                        clearing.blend
                    );
                    const auto level = pulled >= One<Float8>();
                    lowest = select(level, min(lowest, height), lowest);
                    const auto share = select(level, Zero<Float8>(), pulled / (One<Float8>() - pulled));
                    sums += share * height;
                    shares += share;
                }
                store(select(lowest < Float8(std::numeric_limits<Float>::max()), lowest, sums / shares),
                      heightsOut + i);
            }
        }
        return heights;
    }
}
