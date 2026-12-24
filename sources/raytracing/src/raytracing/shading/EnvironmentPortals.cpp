#include "raytracing/shading/EnvironmentPortals.h"
#include "../../stdafx.h"

#include <algorithm>
#include <cmath>

namespace raytracer
{
    Float EnvironmentPortals::sampleShare() noexcept
    {
        return Half<Float>();
    }

    EnvironmentPortals::EnvironmentPortals() noexcept : count()
    {
    }

    EnvironmentPortals::EnvironmentPortals(const std::span<const EnvironmentPortal> portals) noexcept
        : count(std::min(portals.size(), MaxPortals))
    {
        // set once per scene: lane by lane
        for (auto index = Zero<ASizeT>(); index < count; ++index)
        {
            const auto& portal = portals[index];
            centerX[index] = x(portal.center);
            centerY[index] = y(portal.center);
            centerZ[index] = z(portal.center);
            axisUX[index] = x(portal.axisU);
            axisUY[index] = y(portal.axisU);
            axisUZ[index] = z(portal.axisU);
            axisVX[index] = x(portal.axisV);
            axisVY[index] = y(portal.axisV);
            axisVZ[index] = z(portal.axisV);
            normalX[index] = x(portal.normal);
            normalY[index] = y(portal.normal);
            normalZ[index] = z(portal.normal);
            halfWidths[index] = portal.halfWidth;
            halfHeights[index] = portal.halfHeight;
        }
    }

    EnvironmentPortals::EnvironmentPortals(
        const std::span<const EnvironmentPortal> portals, const Brightness& brightness
    )
        : EnvironmentPortals(portals)
    {
        if (!brightness || count == Zero<ASizeT>())
        {
            return;
        }
        // a table per frame: portals of the same axes share one
        auto frames = std::vector<ASizeT>();
        for (auto index = Zero<ASizeT>(); index < count; ++index)
        {
            const auto& portal = portals[index];
            const auto same = std::ranges::find_if(frames, [&portals, &portal](const ASizeT other)
            {
                return allTrue3(portals[other].axisU == portal.axisU) && allTrue3(portals[other].axisV == portal.axisV);
            });
            tableStarts[index] = static_cast<Float>(static_cast<ASizeT>(same - frames.begin()) * TableValues);
            if (same == frames.end())
            {
                frames.push_back(index);
            }
        }
        tableSums.assign(frames.size() * TableValues, Zero<Float>());

        constexpr auto Row = TableCells + 1;
        alignas(YMM_ALIGNMENT) static constexpr Float Lanes[Float8::SIZE] = {0, 1, 2, 3, 4, 5, 6, 7};
        const auto step = Pi<Float>() / static_cast<Float>(TableCells);
        auto cells = std::vector<double>(TableCells * TableCells);
        auto sums = std::vector<double>(TableValues);
        for (auto frame = Zero<ASizeT>(); frame < frames.size(); ++frame)
        {
            const auto& portal = portals[frames[frame]];
            const auto axisU = Float3x8(convert<Float3>(portal.axisU));
            const auto axisV = Float3x8(convert<Float3>(portal.axisV));
            const auto normal = Float3x8(convert<Float3>(portal.normal));
            // each cell's brightness times the solid angle per alpha and beta, the mean of 2 x 2 points of it (a
            // bright part's edge through a cell gives it a share: by its middle alone, the samples that find the
            // part in a cell taken as dim count many times their share), 8 cells of a row at a time
#pragma omp parallel for
            for (int row = 0; row < static_cast<int>(TableCells); ++row)
            {
                for (auto column = Zero<ASizeT>(); column < TableCells; column += Float8::SIZE)
                {
                    auto values = Zero<Float8>();
                    for (auto point = Zero<ASizeT>(); point < 4; ++point)
                    {
                        const auto alongRow = static_cast<Float>(point % 2 == 0 ? 0.25 : 0.75);
                        const auto alongColumn = static_cast<Float>(point < 2 ? 0.25 : 0.75);
                        const auto beta =
                            Float8((static_cast<Float>(row) + alongColumn) * step - Half<Float>() * Pi<Float>());
                        const auto alpha = (Float8(static_cast<Float>(column) + alongRow) + Float8(Lanes))
                                * Float8(step)
                            - Float8(Half<Float>() * Pi<Float>());
                        Float8 sinBeta, cosBeta, sinAlpha, cosAlpha;
                        sincos(beta, sinBeta, cosBeta);
                        sincos(alpha, sinAlpha, cosAlpha);
                        // (tan alpha, tan beta, 1) times both cosines, as PortalView has it: its length is d times
                        // them, and the solid angle (1 + x^2) (1 + y^2) / d^3 their product per its cube
                        const auto cosines = cosAlpha * cosBeta;
                        const auto towards =
                            axisU * (sinAlpha * cosBeta) + axisV * (cosAlpha * sinBeta) - normal * cosines;
                        const auto distance = length(towards);
                        const auto solidAngle = cosines / (distance * distance * distance);
                        const auto value = max(brightness(towards / distance), Zero<Float8>()) * solidAngle;
                        // a direction along the portal's plane has no length here, and no solid angle
                        values += select(value == value, value, Zero<Float8>());
                    }
                    for (auto lane = Zero<ASizeT>(); lane < Float8::SIZE; ++lane)
                    {
                        const auto value = static_cast<double>(values[lane]);
                        cells[static_cast<ASizeT>(row) * TableCells + column + lane] =
                            std::isfinite(value) ? value : 0.0;
                    }
                }
            }
            // summed in double: the table's values are differences of sums over up to all its cells
            std::ranges::fill(sums, 0.0);
            for (auto row = Zero<ASizeT>(); row < TableCells; ++row)
            {
                auto along = 0.0;
                for (auto column = Zero<ASizeT>(); column < TableCells; ++column)
                {
                    along += cells[row * TableCells + column];
                    sums[(row + 1) * Row + column + 1] = sums[row * Row + column + 1] + along;
                }
            }
            const auto whole = sums.back();
            if (!(whole > 0.0))
            {
                continue;
            }
            for (auto value = Zero<ASizeT>(); value < TableValues; ++value)
            {
                tableSums[frame * TableValues + value] = static_cast<Float>(sums[value] / whole);
            }
        }
    }

    bool EnvironmentPortals::hasTables() const noexcept
    {
        return !tableSums.empty();
    }

    const Float* EnvironmentPortals::tables() const noexcept
    {
        return tableSums.data();
    }

    bool EnvironmentPortals::empty() const noexcept
    {
        return count == Zero<ASizeT>();
    }

    ASizeT EnvironmentPortals::size() const noexcept
    {
        return count;
    }
}
