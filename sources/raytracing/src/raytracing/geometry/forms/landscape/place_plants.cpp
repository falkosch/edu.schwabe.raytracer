#include "raytracing/geometry/forms/landscape/place_plants.h"
#include "../../../../stdafx.h"

#include "raytracing/common/lane_random.h"
#include "raytracing/geometry/forms/landscape/PlantGrid.h"
#include "raytracing/geometry/forms/landscape/ground_at.h"
#include "raytracing/geometry/forms/landscape/outline_distances.h"

#include <shading/sampling.h>

#include <algorithm>
#include <bit>
#include <cmath>

namespace raytracer
{
    namespace
    {
        // What a plant's random numbers are for
        enum Use : UInt_32
        {
            ExistsUse,
            XUse,
            ZUse,
            TurnUse,
            SizeUse,
            VariantUse,
        };

        // The squares that hold a kind's plants: a power of two wide, so that each holds from 1 to 4 of them and most
        // densities share their squares with those near them
        struct Squares
        {
            Float side{};
            // the plants in each, on average
            Float plants{};
            // the first square along x and z and how many
            int firstColumn{};
            int firstRow{};
            int columns{};
            int rows{};
        };

        constexpr auto MostPerSquare = 4;

        [[nodiscard]] Squares squaresOf(const PlantSpread& kind, const Float2& size, const ASizeT most) noexcept
        {
            Squares squares;
            // (a density of more than all plants on a small part of the landscape would only take time)
            const auto area = x(size) * y(size);
            const auto density = min(kind.density, static_cast<Float>(MostPerSquare) * static_cast<Float>(most) / area);
            if (!(density > Zero<Float>()))
            {
                return squares;
            }
            auto exponent = 0;
            static_cast<void>(std::frexp(std::sqrt(One<Float>() / density), &exponent));
            squares.side = std::ldexp(One<Float>(), exponent);
            squares.plants = density * squares.side * squares.side;
            const auto along = [&](const Float length, int& first, int& count)
            {
                first = static_cast<int>(std::floor(-Half<Float>() * length / squares.side));
                count = static_cast<int>(std::ceil(Half<Float>() * length / squares.side)) - first;
            };
            along(x(size), squares.firstColumn, squares.columns);
            along(y(size), squares.firstRow, squares.rows);
            return squares;
        }

        // The seed of the kind's places: its own, another one for each kind before it that has the same, or they would
        // seek the same places
        [[nodiscard]] UInt_32 seedOf(const std::span<const PlantSpread> kinds, const ASizeT index) noexcept
        {
            const auto seed = kinds[index].seed;
            const auto before =
                static_cast<UInt_32>(std::ranges::count(kinds.first(index), seed, &PlantSpread::seed));
            // (apart from the seeds of its rows)
            return before == Zero<UInt_32>() ? seed : shading::deriveSeed(seed, ~before);
        }

        // Whether the cuts take the ground away there: one reaches from below its height to above it
        [[nodiscard]] bool isOpen(const CSGLayer& cuts, const Mesh& ground, const Float atX, const Float atZ) noexcept
        {
            const auto under = groundAt(ground, atX, atZ);
            if (!under)
            {
                return false;
            }
            const auto height = under->first;
            const auto above = max(y(cuts.getBounding().maximum), height) + One<Float>();
            const auto down = RayCast(
                Ray(Float4(atX, above, atZ, One<Float>()), -OneY<Float4>()), Zero<Float4::VectorBoolType>(),
                Zero<Size2>(), std::numeric_limits<Float>::max()
            );
            SpanList spans;
            cuts.findSpans(down, spans);
            return std::ranges::any_of(spans, [distance = above - height](const Span& span)
            {
                return span.entry.distance <= distance && span.exit.distance >= distance;
            });
        }

        // Whether the cuts open the ground anywhere under a crown: at its middle, and on circles of half and all of its
        // radius
        [[nodiscard]] bool standsOverCut(
            const CSGLayer& cuts, const Mesh& ground, const Float atX, const Float atZ, const Float radius
        ) noexcept
        {
            const auto& bounds = cuts.getBounding();
            // (seen from above)
            const auto foot = Float4(atX, Zero<Float>(), atZ, Zero<Float>());
            const auto apart = blend<false, true, false, true>(
                clamp(foot, bounds.minimum, bounds.maximum) - foot, Zero<Float4>()
            );
            if (dot3(apart, apart) > radius * radius)
            {
                return false;
            }
            if (isOpen(cuts, ground, atX, atZ))
            {
                return true;
            }
            constexpr auto Directions = 16;
            for (auto direction = 0; direction < Directions; ++direction)
            {
                const auto angle = Two<Float>() * Pi<Float>() * static_cast<Float>(direction)
                    / static_cast<Float>(Directions);
                const auto reach = direction % 2 == 0 ? radius : Half<Float>() * radius;
                if (isOpen(
                    cuts, ground, atX + reach * vectorization::cos(angle), atZ + reach * vectorization::sin(angle)
                ))
                {
                    return true;
                }
            }
            return false;
        }

        // Tells the plants that a kind puts into 8 squares, at most one into each: those that the ground and the
        // clearings let grow
        class Sower
        {
        public:
            Sower(
                const Mesh& ground, const Float2& size, const std::span<const LevelClearing> clearings,
                const CSGLayer* const cuts, const PlantSpread& kind, const Squares& squares, const UInt_32 index,
                const UInt_32 seed
            ) noexcept
                : ground(&ground), halfSize(Half<Float2>() * size), clearings(clearings), cuts(cuts), kind(&kind),
                  squares(&squares), index(index), seed(seed),
                  leastLevel(kind.steepest < static_cast<Float>(90) ? levelOf(kind.steepest) : Zero<Float>()),
                  mostLevel(kind.flattest > Zero<Float>() ? levelOf(kind.flattest) : Two<Float>())
            {
            }

            // The plants of the number in the squares of a row from the column on
            void sow(const int number, const int row, const int column, std::vector<PlantPlace>& placesOut) const
            {
                const auto rowSeed = shading::deriveSeed(seed, static_cast<UInt_32>(squares->firstRow + row));
                const auto seeds = shading::deriveSeeds(
                    shading::deriveSeeds(rowSeed, static_cast<UInt_32>(squares->firstColumn + column)),
                    UInt8_32(static_cast<UInt_32>(number))
                );
                const auto lanes = Float8(Float4(0, 1, 2, 3), Float4(4, 5, 6, 7));
                const auto side = Float8(squares->side);
                const auto xs =
                    (Float8(static_cast<Float>(squares->firstColumn + column)) + lanes + laneRandom(seeds, XUse))
                    * side;
                const auto zs = (Float8(static_cast<Float>(squares->firstRow + row)) + laneRandom(seeds, ZUse)) * side;
                const auto sizes = mix(
                    Float8(kind->leastSize), Float8(kind->mostSize), laneRandom(seeds, SizeUse)
                );
                auto grows = (lanes < Float8(static_cast<Float>(squares->columns - column)))
                    & (Float8(static_cast<Float>(number)) + laneRandom(seeds, ExistsUse) < Float8(squares->plants))
                    & (abs(xs) < Float8(x(halfSize))) & (abs(zs) < Float8(y(halfSize)));
                for (const auto& clearing : clearings)
                {
                    if (!anyTrue(grows))
                    {
                        return;
                    }
                    if (!clearing.outline.empty())
                    {
                        grows = grows
                            & (outlineDistances(clearing.outline, xs, zs)
                                >= Float8(clearing.margin) + Float8(kind->crownRadius) * sizes);
                    }
                }
                const auto turns = Float8(static_cast<Float>(360)) * laneRandom(seeds, TurnUse);
                const auto variants = laneRandom(seeds, VariantUse) * Float8(static_cast<Float>(kind->variants));
                for (auto bits = static_cast<UInt_32>(isNegative(grows)); bits != Zero<UInt_32>();
                     bits &= bits - One<UInt_32>())
                {
                    const auto lane = static_cast<ASizeT>(std::countr_zero(bits));
                    const auto under = groundAt(*ground, xs[lane], zs[lane]);
                    if (!under)
                    {
                        continue;
                    }
                    const auto [height, level] = *under;
                    if (height >= kind->lowest && height <= kind->highest && level >= leastLevel && level <= mostLevel
                        && !(cuts
                            && standsOverCut(*cuts, *ground, xs[lane], zs[lane], kind->crownRadius * sizes[lane])))
                    {
                        placesOut.push_back({
                            .position = Float4(xs[lane], height, zs[lane], One<Float>()), .turn = turns[lane],
                            .size = sizes[lane], .kind = index,
                            .variant = min(static_cast<UInt_32>(variants[lane]), kind->variants - One<UInt_32>())
                        });
                    }
                }
            }

        private:
            const Mesh* ground;
            Float2 halfSize;
            std::span<const LevelClearing> clearings;
            const CSGLayer* cuts;
            const PlantSpread* kind;
            const Squares* squares;
            UInt_32 index;
            UInt_32 seed;
            // the normal's y at the steepest and at the flattest slope
            Float leastLevel;
            Float mostLevel;

            [[nodiscard]] static Float levelOf(const Float slope) noexcept
            {
                return vectorization::cos(slope * Pi<Float>() / static_cast<Float>(180));
            }
        };
    }

    std::vector<PlantPlace> placePlants(
        const Mesh& ground, const Float2& size, const std::span<const LevelClearing> clearings,
        const std::span<const PlantSpread> kinds, const CSGLayer* const cuts, const ASizeT most
    )
    {
        std::vector<Squares> squaresByKind;
        auto expected = Zero<Float>();
        for (const auto& kind : kinds)
        {
            squaresByKind.push_back(squaresOf(kind, size, most));
            const auto& squares = squaresByKind.back();
            expected += squares.plants * static_cast<Float>(squares.columns) * static_cast<Float>(squares.rows);
        }
        PlantGrid standing(size, static_cast<ASizeT>(min(expected, static_cast<Float>(most))));
        std::vector<PlantPlace> places;
        for (auto index = Zero<ASizeT>(); index < kinds.size(); ++index)
        {
            const auto& kind = kinds[index];
            const auto& squares = squaresByKind[index];
            const Sower sower(
                ground, size, clearings, cuts, kind, squares, static_cast<UInt_32>(index), seedOf(kinds, index)
            );
            // the first of each square everywhere, then the second: a higher density adds to them
            for (auto number = 0; number < MostPerSquare && static_cast<Float>(number) < squares.plants; ++number)
            {
                std::vector<std::vector<PlantPlace>> rows(static_cast<ASizeT>(squares.rows));
#pragma omp parallel for schedule(dynamic)
                for (auto row = 0; row < squares.rows; ++row)
                {
                    for (auto column = 0; column < squares.columns; column += static_cast<int>(Float8::SIZE))
                    {
                        sower.sow(number, row, column, rows[static_cast<ASizeT>(row)]);
                    }
                }
                // one after the other: which of two that are too near stands doesn't depend on the threads
                for (const auto& row : rows)
                {
                    for (const auto& place : row)
                    {
                        const auto atX = x(place.position);
                        const auto atZ = z(place.position);
                        if (places.size() == most)
                        {
                            return places;
                        }
                        if (!(kind.spacing > Zero<Float>()) || !standing.anyNearer(atX, atZ, kind.spacing))
                        {
                            standing.add(atX, atZ);
                            places.push_back(place);
                        }
                    }
                }
            }
        }
        return places;
    }
}
