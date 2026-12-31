#include "raytracing/geometry/forms/landscape/dig_pits.h"
#include "../../../../stdafx.h"

#include "raytracing/geometry/forms/landscape/PitProfile.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <unordered_map>

namespace raytracer
{
    namespace
    {
        constexpr auto Lanes = Float8::SIZE;

        // The most parts along a cell's side, a power of two
        constexpr UInt_32 MostParts = 16;
        // The steps along it of the lattice that all points lie on, those in the middle of the smallest parts too
        constexpr UInt_32 PerCell = 2 * MostParts;

        // How many parts a pit's radius is to take, and how many it needs to be a pit at all
        constexpr auto PartsPerRadius = static_cast<Float>(5);
        constexpr auto FewestPerRadius = static_cast<Float>(1.5);

        // A cell that pits reach, into how many parts its sides are divided, and its pits among the reached ones
        struct DugCell
        {
            UInt_32 number{};
            UInt_32 parts{1};
            ASizeT firstPit{};
            ASizeT endPit{};
        };

        class PitDigger
        {
        public:
            PitDigger(HeightGrid& ground, const std::span<const GroundPit> pits)
                : ground(&ground), before(ground.getHeights()), columns(static_cast<UInt_32>(ground.getColumns())),
                  cellColumns(columns - One<UInt_32>()),
                  cellRows(static_cast<UInt_32>(ground.getRows()) - One<UInt_32>()),
                  gridPoints(columns * static_cast<UInt_32>(ground.getRows()))
            {
                for (const auto& pit : pits)
                {
                    reach(pit);
                }
                std::ranges::sort(reached);
                for (auto first = Zero<ASizeT>(); first < reached.size();)
                {
                    DugCell cell{
                        .number = reached[first].first, .parts = One<UInt_32>(), .firstPit = first, .endPit = first
                    };
                    for (; cell.endPit < reached.size() && reached[cell.endPit].first == cell.number; ++cell.endPit)
                    {
                        cell.parts = max(cell.parts, partsByPit[reached[cell.endPit].second]);
                    }
                    first = cell.endPit;
                    cells.push_back(cell);
                }
                // and those beside a finer one, whose points on their common side they take
                const auto finer = cells;
                for (const auto& cell : finer)
                {
                    if (cell.parts > One<UInt_32>())
                    {
                        // (none lies in the outermost row or column)
                        for (const auto beside : {
                                 cell.number - One<UInt_32>(), cell.number + One<UInt_32>(), cell.number - cellColumns,
                                 cell.number + cellColumns
                             })
                        {
                            if (!find(finer, beside))
                            {
                                cells.push_back({.number = beside});
                            }
                        }
                    }
                }
                std::ranges::sort(cells, {}, &DugCell::number);
                const auto repeated = std::ranges::unique(cells, {}, &DugCell::number);
                cells.erase(repeated.begin(), repeated.end());
            }

            [[nodiscard]] DugGround dig()
            {
                for (const auto& cell : cells)
                {
                    dug.cells.push_back(cell.number);
                    // the points first, the facets by their heights
                    pending.clear();
                    overParts(cell, [](const auto&...) {});
                    sink(cell);
                    const auto firstFacet = dug.facets.size();
                    overParts(cell, [this](const std::vector<UInt_32>& outline, const UInt_32 middle)
                    {
                        addFacets(outline, middle);
                    });
                    bareFacets(cell, firstFacet);
                }
                return std::move(dug);
            }

        private:
            static constexpr auto None = ~UInt_32{};

            HeightGrid* ground;
            // the ground before the pits
            HeightGrid::Values before;
            UInt_32 columns;
            UInt_32 cellColumns;
            UInt_32 cellRows;
            UInt_32 gridPoints;
            // the pits that show, the parts that each needs, and the cells with the pits that reach them
            std::vector<PitProfile> profiles;
            std::vector<UInt_32> partsByPit;
            std::vector<std::pair<UInt_32, UInt_32>> reached;
            std::vector<DugCell> cells;
            DugGround dug;
            // the numbers of the points between the grid's, by their place on the lattice
            std::unordered_map<std::uint64_t, UInt_32> numbers;
            // the points of a cell that the pits may move
            std::vector<UInt_32> pending;

            [[nodiscard]] static const DugCell*
            find(const std::vector<DugCell>& sorted, const UInt_32 number) noexcept
            {
                const auto found = std::ranges::lower_bound(sorted, number, {}, &DugCell::number);
                return found != sorted.end() && found->number == number ? &*found : nullptr;
            }

            [[nodiscard]] UInt_32 partsOf(const UInt_32 number) const noexcept
            {
                const auto* const cell = find(cells, number);
                return cell ? cell->parts : One<UInt_32>();
            }

            [[nodiscard]] Float4 pointBefore(const UInt_32 column, const UInt_32 row) const noexcept
            {
                const auto place = row * ground->getStride() + column;
                return Float4(ground->getXs()[place], before[place], ground->getZs()[place], One<Float>());
            }

            // Where a point lies, in the ground as it was if it is the grid's
            [[nodiscard]] Float4 placeOf(const UInt_32 number) const noexcept
            {
                return number < gridPoints ? pointBefore(number % columns, number / columns)
                                           : dug.points[number - gridPoints];
            }

            void reach(const GroundPit& pit)
            {
                const auto longest = max(x(ground->getSpacing()), y(ground->getSpacing()));
                if (!(pit.radius * static_cast<Float>(MostParts) >= FewestPerRadius * longest)
                    || !(pit.depth > Zero<Float>()) || cellColumns < 3u || cellRows < 3u)
                {
                    return;
                }
                auto parts = One<UInt_32>();
                while (parts < MostParts && longest / static_cast<Float>(parts) > pit.radius / PartsPerRadius)
                {
                    parts *= 2u;
                }
                const auto profile = PitProfile(pit);
                const auto index = static_cast<UInt_32>(profiles.size());
                const auto middle = profile.getMiddle();
                const auto within = profile.getReach();
                // (a point lies off its place on the grid by less than a step)
                const auto range = [&](const Float at, const Float spacing, const UInt_32 count)
                {
                    const auto half = Half<Float>() * static_cast<Float>(count);
                    const auto cellOf = [&](const Float value)
                    {
                        return static_cast<UInt_32>(clamp(
                            value / spacing + half, One<Float>(), static_cast<Float>(count - 2u)
                        ));
                    };
                    return std::pair(cellOf(at - within - spacing), cellOf(at + within + spacing));
                };
                const auto [firstColumn, lastColumn] = range(x(middle), x(ground->getSpacing()), cellColumns);
                const auto [firstRow, lastRow] = range(y(middle), y(ground->getSpacing()), cellRows);
                const auto others = reached.size();
                for (auto row = firstRow; row <= lastRow; ++row)
                {
                    for (auto column = firstColumn; column <= lastColumn; ++column)
                    {
                        const auto p00 = pointBefore(column, row);
                        const auto p10 = pointBefore(column + One<UInt_32>(), row);
                        const auto p01 = pointBefore(column, row + One<UInt_32>());
                        const auto p11 = pointBefore(column + One<UInt_32>(), row + One<UInt_32>());
                        const auto least = min(min(p00, p10), min(p01, p11));
                        const auto most = max(max(p00, p10), max(p01, p11));
                        const auto at = Float4(x(middle), Zero<Float>(), y(middle), Zero<Float>());
                        const auto level = OneX<Float4>() + OneZ<Float4>();
                        const auto off = max(max(least - at, at - most), Zero<Float4>()) * level;
                        if (dot3(off, off) < within * within)
                        {
                            reached.emplace_back(row * cellColumns + column, index);
                        }
                    }
                }
                if (reached.size() > others)
                {
                    profiles.push_back(profile);
                    partsByPit.push_back(parts);
                }
            }

            // The number of the cell's point at the steps u along x and v along z, a new one if it isn't there yet
            [[nodiscard]] UInt_32 pointAt(const DugCell& cell, const UInt_32 u, const UInt_32 v)
            {
                const auto column = cell.number % cellColumns;
                const auto row = cell.number / cellColumns;
                const auto alongX = column * PerCell + u;
                const auto alongZ = row * PerCell + v;
                // the ground stays as it is from the outermost cells' inner sides on
                const auto sinks = alongX > PerCell && alongX < (cellColumns - One<UInt_32>()) * PerCell
                    && alongZ > PerCell
                    && alongZ < (cellRows - One<UInt_32>()) * PerCell;
                if (u % PerCell == Zero<UInt_32>() && v % PerCell == Zero<UInt_32>())
                {
                    const auto number = alongZ / PerCell * columns + alongX / PerCell;
                    if (sinks)
                    {
                        pending.push_back(number);
                    }
                    return number;
                }
                const auto [entry, added] = numbers.try_emplace(
                    static_cast<std::uint64_t>(alongZ) << 32 | alongX,
                    gridPoints + static_cast<UInt_32>(dug.points.size())
                );
                if (added)
                {
                    dug.points.push_back(onCell(column, row, u, v));
                    if (sinks)
                    {
                        pending.push_back(entry->second);
                    }
                }
                return entry->second;
            }

            // The point on the cell's two facets as they were
            [[nodiscard]] Float4 onCell(
                const UInt_32 column, const UInt_32 row, const UInt_32 u, const UInt_32 v
            ) const noexcept
            {
                const auto p00 = pointBefore(column, row);
                const auto p10 = pointBefore(column + One<UInt_32>(), row);
                const auto p01 = pointBefore(column, row + One<UInt_32>());
                const auto p11 = pointBefore(column + One<UInt_32>(), row + One<UInt_32>());
                const auto alongX = Float4(static_cast<Float>(u) / static_cast<Float>(PerCell));
                const auto alongZ = Float4(static_cast<Float>(v) / static_cast<Float>(PerCell));
                // split as the mesh splits it (Mesh::buildLandscapeMesh)
                if (std::abs(y(p00) - y(p11)) <= std::abs(y(p10) - y(p01)))
                {
                    return u >= v ? p00 + (p10 - p00) * alongX + (p11 - p10) * alongZ
                                  : p00 + (p01 - p00) * alongZ + (p11 - p01) * alongX;
                }
                return u + v <= PerCell
                           ? p00 + (p10 - p00) * alongX + (p01 - p00) * alongZ
                           : p11 + (p01 - p11) * (One<Float4>() - alongX) + (p10 - p11) * (One<Float4>() - alongZ);
            }

            // Brings the cell's new points to their heights, 8 at a time
            void sink(const DugCell& cell)
            {
                if (cell.firstPit == cell.endPit)
                {
                    return;
                }
                std::ranges::sort(pending);
                const auto repeated = std::ranges::unique(pending);
                pending.erase(repeated.begin(), repeated.end());
                for (auto first = Zero<ASizeT>(); first < pending.size(); first += Lanes)
                {
                    alignas(YMM_ALIGNMENT) std::array<Float, Lanes> xs{};
                    alignas(YMM_ALIGNMENT) std::array<Float, Lanes> zs{};
                    const auto count = min(pending.size() - first, Lanes);
                    for (auto lane = Zero<ASizeT>(); lane < count; ++lane)
                    {
                        const auto number = pending[first + lane];
                        const auto point = placeOf(number);
                        xs[lane] = x(point);
                        zs[lane] = z(point);
                    }
                    auto down = Zero<Float8>();
                    auto up = Zero<Float8>();
                    for (auto pit = cell.firstPit; pit < cell.endPit; ++pit)
                    {
                        const auto shift = profiles[reached[pit].second].shift(Float8(xs.data()), Float8(zs.data()));
                        down = min(down, shift);
                        up = max(up, shift);
                    }
                    const auto shifts = down + up;
                    for (auto lane = Zero<ASizeT>(); lane < count; ++lane)
                    {
                        const auto number = pending[first + lane];
                        if (number < gridPoints)
                        {
                            const auto place = number / columns * ground->getStride() + number % columns;
                            ground->getHeights()[place] = before[place] + shifts[lane];
                        }
                        else
                        {
                            dug.points[number - gridPoints] += OneY<Float4>() * Float4(shifts[lane]);
                        }
                    }
                }
            }

            // Calls the function with the outline of each part of the cell, counterclockwise from above and from its
            // corner at the lowest x and z on, and the point in its middle, None for a part with its corners alone
            template <typename Function>
            void overParts(const DugCell& cell, const Function& function)
            {
                const auto size = PerCell / cell.parts;
                const auto last = cell.parts - One<UInt_32>();
                std::vector<UInt_32> outline;
                for (auto part = Zero<UInt_32>(); part < cell.parts * cell.parts; ++part)
                {
                    const auto u = part % cell.parts * size;
                    const auto v = part / cell.parts * size;
                    // how many points each side has, the first of its two corners among them
                    const auto pointsOn = [&](const bool outer, const UInt_32 beside)
                    {
                        return outer ? max(partsOf(beside) / cell.parts, One<UInt_32>()) : One<UInt_32>();
                    };
                    outline.clear();
                    const auto addSide = [&](
                        const UInt_32 count, const UInt_32 fromU, const UInt_32 fromV, const UInt_32 toU,
                        const UInt_32 toV
                    )
                    {
                        for (auto point = Zero<UInt_32>(); point < count; ++point)
                        {
                            outline.push_back(pointAt(
                                cell, (fromU * (count - point) + toU * point) / count,
                                (fromV * (count - point) + toV * point) / count
                            ));
                        }
                    };
                    addSide(pointsOn(u == Zero<UInt_32>(), cell.number - One<UInt_32>()), u, v, u, v + size);
                    addSide(pointsOn(v == last * size, cell.number + cellColumns), u, v + size, u + size, v + size);
                    addSide(pointsOn(u == last * size, cell.number + One<UInt_32>()), u + size, v + size, u + size, v);
                    addSide(pointsOn(v == Zero<UInt_32>(), cell.number - cellColumns), u + size, v, u, v);
                    function(
                        outline, outline.size() == 4u ? None : pointAt(cell, u + size / 2u, v + size / 2u)
                    );
                }
            }

            [[nodiscard]] Float heightOf(const UInt_32 number) const noexcept
            {
                return number < gridPoints
                           ? ground->getHeights()[number / columns * ground->getStride() + number % columns]
                           : y(dug.points[number - gridPoints]);
            }

            void addFacets(const std::vector<UInt_32>& outline, const UInt_32 middle)
            {
                if (middle != None)
                {
                    for (auto corner = Zero<ASizeT>(); corner < outline.size(); ++corner)
                    {
                        dug.facets.emplace_back(outline[corner], outline[(corner + 1) % outline.size()], middle);
                    }
                    return;
                }
                const auto p00 = outline[0];
                const auto p01 = outline[1];
                const auto p11 = outline[2];
                const auto p10 = outline[3];
                if (std::abs(heightOf(p00) - heightOf(p11)) <= std::abs(heightOf(p10) - heightOf(p01)))
                {
                    dug.facets.emplace_back(p00, p01, p11);
                    dug.facets.emplace_back(p00, p11, p10);
                }
                else
                {
                    dug.facets.emplace_back(p00, p01, p10);
                    dug.facets.emplace_back(p10, p01, p11);
                }
            }

            // Tells which of the cell's facets show bare earth, by their middles, 8 at a time
            void bareFacets(const DugCell& cell, const ASizeT firstFacet)
            {
                dug.bare.resize(dug.facets.size());
                if (cell.firstPit == cell.endPit)
                {
                    return;
                }
                constexpr auto Third = static_cast<Float>(1.0 / 3.0);
                // (UInt3 has 64-bit components in double precision)
                const auto corner = [&](const auto number) { return placeOf(static_cast<UInt_32>(number)); };
                for (auto first = firstFacet; first < dug.facets.size(); first += Lanes)
                {
                    alignas(YMM_ALIGNMENT) std::array<Float, Lanes> xs{};
                    alignas(YMM_ALIGNMENT) std::array<Float, Lanes> zs{};
                    const auto count = min(dug.facets.size() - first, Lanes);
                    for (auto lane = Zero<ASizeT>(); lane < count; ++lane)
                    {
                        const auto& facet = dug.facets[first + lane];
                        const auto middle =
                            (corner(x(facet)) + corner(y(facet)) + corner(z(facet))) * Float4(Third);
                        xs[lane] = x(middle);
                        zs[lane] = z(middle);
                    }
                    auto bits = Zero<UInt_32>();
                    for (auto pit = cell.firstPit; pit < cell.endPit; ++pit)
                    {
                        bits |= static_cast<UInt_32>(isNegative(
                            profiles[reached[pit].second].bare(Float8(xs.data()), Float8(zs.data()))
                        ));
                    }
                    for (auto lane = Zero<ASizeT>(); lane < count; ++lane)
                    {
                        dug.bare[first + lane] = (bits >> lane & One<UInt_32>()) != Zero<UInt_32>();
                    }
                }
            }
        };
    }

    DugGround digPits(HeightGrid& ground, const std::span<const GroundPit> pits)
    {
        return pits.empty() ? DugGround{} : PitDigger(ground, pits).dig();
    }
}
