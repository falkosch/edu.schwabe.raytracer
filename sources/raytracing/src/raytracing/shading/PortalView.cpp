#include "raytracing/shading/PortalView.h"
#include "../../stdafx.h"

#include <bit>

namespace raytracer
{
    namespace
    {
        // A point counts as in front of a portal from this share of the portal's size on (half its width and height
        // summed): nearer, its rectangle is all of the half-space
        constexpr auto MinDepth = static_cast<Float>(1e-4);

        // The blocks of 8 that hold the portals
        [[nodiscard]] ASizeT blocksOf(const EnvironmentPortals& portals) noexcept
        {
            return (portals.size() + Float8::SIZE - One<ASizeT>()) / Float8::SIZE;
        }

        constexpr auto Cells = static_cast<Float>(EnvironmentPortals::TableCells);
        constexpr auto Row = static_cast<Float>(EnvironmentPortals::TableCells + 1);
        // the bisections' steps: a rectangle spans at most all cells
        constexpr auto Steps = std::bit_width(EnvironmentPortals::TableCells);

        // A rectified angle in a table's cells: -pi / 2 at 0, pi / 2 at Cells
        [[nodiscard]] Float8 cellsOf(const Float8& angle) noexcept
        {
            return clamp(
                (angle * Float8(ReciprocalPi<Float>()) + Half<Float8>()) * Float8(Cells), Zero<Float8>(), Float8(Cells)
            );
        }

        // The sums of the tables (beginning at starts, whole numbers) up to the columns (whole numbers) and v, in
        // cells: linear between the two rows around v
        [[nodiscard]] Float8
        sumAtColumn(const Float* const tables, const Float8& starts, const Float8& columns, const Float8& v) noexcept
        {
            const auto row = min(floor(v), Float8(Cells - One<Float>()));
            const auto at = convert<Int8>(starts + row * Float8(Row) + columns);
            const auto below = gather(tables, at);
            const auto above = gather(tables + EnvironmentPortals::TableCells + 1, at);
            return below + (above - below) * (v - row);
        }

        // The sums up to u and v, in cells: bilinear between the four corners around them
        [[nodiscard]] Float8
        sumAt(const Float* const tables, const Float8& starts, const Float8& u, const Float8& v) noexcept
        {
            const auto column = min(floor(u), Float8(Cells - One<Float>()));
            const auto left = sumAtColumn(tables, starts, column, v);
            const auto right = sumAtColumn(tables, starts, column + One<Float8>(), v);
            return left + (right - left) * (u - column);
        }

        // The sums of the tables' columns (whole numbers) up to the rows (whole numbers): the column's cells before
        // the row
        [[nodiscard]] Float8 columnSumAtRow(
            const Float* const tables, const Float8& starts, const Float8& columns, const Float8& rows
        ) noexcept
        {
            const auto at = convert<Int8>(starts + rows * Float8(Row) + columns);
            return gather(tables + 1, at) - gather(tables, at);
        }

        // The brightness per alpha and beta of the cells that hold the directions (x, y, z) of the portals' frames,
        // z > 0: the cell's sum, the difference of its four corners (not negative, though rounding may make it so),
        // per its size
        [[nodiscard]] Float8 cellBrightness(
            const Float* const tables, const Float8& starts, const Float8& alongX, const Float8& alongY,
            const Float8& alongZ
        ) noexcept
        {
            const auto last = Float8(Cells - One<Float>());
            const auto column = min(floor(cellsOf(atan2(alongZ, alongX))), last);
            const auto row = min(floor(cellsOf(atan2(alongZ, alongY))), last);
            const auto sum = columnSumAtRow(tables, starts, column, row + One<Float8>())
                - columnSumAtRow(tables, starts, column, row);
            return max(sum, Zero<Float8>()) * Float8(Cells * ReciprocalPi<Float>() * (Cells * ReciprocalPi<Float>()));
        }

        // The sums of the columns up to v, in cells
        [[nodiscard]] Float8
        columnSumAt(const Float* const tables, const Float8& starts, const Float8& columns, const Float8& v) noexcept
        {
            const auto row = min(floor(v), Float8(Cells - One<Float>()));
            const auto below = columnSumAtRow(tables, starts, columns, row);
            const auto above = columnSumAtRow(tables, starts, columns, row + One<Float8>());
            return below + (above - below) * (v - row);
        }
    }

    PortalView::PortalView() noexcept
        : portals(), perArea(), byBrightness(), lowX(Uninitialized{}), highX(Uninitialized{}), lowY(Uninitialized{}),
          highY(Uninitialized{}), lowAlpha(Uninitialized{}), extentAlpha(Uninitialized{}), lowBeta(Uninitialized{}),
          extentBeta(Uninitialized{}), areas(Uninitialized{}), starts(Uninitialized{}), lowU(Uninitialized{}),
          highU(Uninitialized{}), lowV(Uninitialized{}), highV(Uninitialized{})
    {
    }

    PortalView::PortalView(const EnvironmentPortals& portalsIn, const Float4& point, const Float4& normal) noexcept
        : PortalView(portalsIn, point, normal, Zero<Float>())
    {
    }

    PortalView::PortalView(const EnvironmentPortals& portalsIn, const Float4& point) noexcept
        : PortalView(portalsIn, point, Zero<Float4>(), One<Float>())
    {
    }

    PortalView::PortalView(
        const EnvironmentPortals& portalsIn, const Float4& point, const Float4& normal, const Float allowance
    ) noexcept
        : PortalView()
    {
        portals = &portalsIn;
        byBrightness = portalsIn.hasTables();
        const auto from = Float3x8(convert<Float3>(point));
        const auto towards = convert<Float3>(normal);
        const auto blocks = blocksOf(portalsIn);
        // behind any portal (by more than the margin of its plane), the point isn't in the room they light
        alignas(YMM_ALIGNMENT) static constexpr Float Lanes[Float8::SIZE] = {0, 1, 2, 3, 4, 5, 6, 7};
        auto outside = Zero<Float8>() > Zero<Float8>();
        for (auto block = Zero<ASizeT>(); block < blocks; ++block)
        {
            const auto first = block * Float8::SIZE;
            const auto local = from
                - Float3x8(
                    portalsIn.centerX.block(first), portalsIn.centerY.block(first), portalsIn.centerZ.block(first)
                );
            const auto depth = dot(
                local,
                Float3x8(portalsIn.normalX.block(first), portalsIn.normalY.block(first), portalsIn.normalZ.block(first))
            );
            const auto behind =
                depth < Float8(-MinDepth) * (portalsIn.halfWidths.block(first) + portalsIn.halfHeights.block(first));
            const auto held =
                Float8(Lanes) + Float8(static_cast<Float>(first)) < Float8(static_cast<Float>(portalsIn.size()));
            outside = outside | (behind & held);
        }
        if (anyTrue(outside))
        {
            for (auto block = Zero<ASizeT>(); block < blocks; ++block)
            {
                const auto first = block * Float8::SIZE;
                lowX.block(first) = One<Float8>();
                highX.block(first) = NegativeOne<Float8>();
                lowY.block(first) = One<Float8>();
                highY.block(first) = NegativeOne<Float8>();
                areas.block(first) = Zero<Float8>();
            }
            return;
        }
        for (auto block = Zero<ASizeT>(); block < blocks; ++block)
        {
            const auto first = block * Float8::SIZE;
            const auto axisU =
                Float3x8(portalsIn.axisUX.block(first), portalsIn.axisUY.block(first), portalsIn.axisUZ.block(first));
            const auto axisV =
                Float3x8(portalsIn.axisVX.block(first), portalsIn.axisVY.block(first), portalsIn.axisVZ.block(first));
            const auto portalNormal = Float3x8(
                portalsIn.normalX.block(first), portalsIn.normalY.block(first), portalsIn.normalZ.block(first)
            );
            const auto& halfWidth = portalsIn.halfWidths.block(first);
            const auto& halfHeight = portalsIn.halfHeights.block(first);
            // the point in the portal's frame: along its edges and in front of it
            const auto local = from
                - Float3x8(
                    portalsIn.centerX.block(first), portalsIn.centerY.block(first), portalsIn.centerZ.block(first)
                );
            const auto depth = dot(local, portalNormal);
            const auto alongU = dot(local, axisU);
            const auto alongV = dot(local, axisV);
            const auto facing = depth > Float8(MinDepth) * (halfWidth + halfHeight);
            const auto perDepth = select(facing, One<Float8>() / depth, Zero<Float8>());
            // the portal in its plane at distance 1 from the point
            const auto wholeLowX = (-halfWidth - alongU) * perDepth;
            const auto wholeHighX = (halfWidth - alongU) * perDepth;
            const auto wholeLowY = (-halfHeight - alongV) * perDepth;
            const auto wholeHighY = (halfHeight - alongV) * perDepth;
            // Its part above the point's horizon: the direction (x, y, 1) rises above it where
            // x slopeX + y slopeY > level (the normal along the portal's axes). The rectangle around that part: an x
            // counts where some y of the portal lifts it above, and a y alike. A slope of 0 leaves its bounds as
            // they are (its quotient, infinite or no number, isn't taken).
            const auto slopeX = dot(axisU, towards);
            const auto slopeY = dot(axisV, towards);
            const auto level = dot(portalNormal, towards) - Float8(allowance);
            const auto mostX = max(slopeX * wholeLowX, slopeX * wholeHighX);
            const auto mostY = max(slopeY * wholeLowY, slopeY * wholeHighY);
            const auto boundX = (level - mostY) / slopeX;
            const auto boundY = (level - mostX) / slopeY;
            const auto partLowX = select(slopeX > Zero<Float8>(), max(wholeLowX, boundX), wholeLowX);
            const auto partHighX = select(slopeX < Zero<Float8>(), min(wholeHighX, boundX), wholeHighX);
            const auto partLowY = select(slopeY > Zero<Float8>(), max(wholeLowY, boundY), wholeLowY);
            const auto partHighY = select(slopeY < Zero<Float8>(), min(wholeHighY, boundY), wholeHighY);
            // rectified
            const auto fromAlpha = atan2(One<Float8>(), partLowX);
            const auto toAlpha = atan2(One<Float8>(), partHighX);
            const auto fromBeta = atan2(One<Float8>(), partLowY);
            const auto toBeta = atan2(One<Float8>(), partHighY);
            const auto alphas = toAlpha - fromAlpha;
            const auto betas = toBeta - fromBeta;
            const auto seen = facing & (mostX + mostY > level) & (alphas > Zero<Float8>()) & (betas > Zero<Float8>());
            lowX.block(first) = select(seen, partLowX, One<Float8>());
            highX.block(first) = select(seen, partHighX, NegativeOne<Float8>());
            lowY.block(first) = select(seen, partLowY, One<Float8>());
            highY.block(first) = select(seen, partHighY, NegativeOne<Float8>());
            lowAlpha.block(first) = fromAlpha;
            extentAlpha.block(first) = alphas;
            lowBeta.block(first) = fromBeta;
            extentBeta.block(first) = betas;
            if (!byBrightness)
            {
                areas.block(first) = select(seen, alphas * betas, Zero<Float8>());
                continue;
            }
            // the brightness in the rectangle, of its table
            const auto fromU = cellsOf(fromAlpha);
            const auto toU = cellsOf(toAlpha);
            const auto fromV = cellsOf(fromBeta);
            const auto toV = cellsOf(toBeta);
            const auto* const tables = portalsIn.tables();
            const auto& tableStarts = portalsIn.tableStarts.block(first);
            const auto brightness = sumAt(tables, tableStarts, toU, toV) - sumAt(tables, tableStarts, fromU, toV)
                - sumAt(tables, tableStarts, toU, fromV) + sumAt(tables, tableStarts, fromU, fromV);
            const auto shining = seen & (brightness > Zero<Float8>());
            lowU.block(first) = fromU;
            highU.block(first) = toU;
            lowV.block(first) = fromV;
            highV.block(first) = toV;
            areas.block(first) = select(shining, brightness, Zero<Float8>());
            // a portal that shows no brightness passes no direction
            lowX.block(first) = select(shining, lowX.block(first), One<Float8>());
            highX.block(first) = select(shining, highX.block(first), NegativeOne<Float8>());
        }
        // where each portal begins in the areas' sum: a running sum, one by one
        auto sum = Zero<Float>();
        for (auto index = Zero<ASizeT>(); index < blocks * Float8::SIZE; ++index)
        {
            starts[index] = sum;
            sum += areas[index];
        }
        if (!(sum > Zero<Float>()))
        {
            return;
        }
        perArea = One<Float>() / sum;
        for (auto block = Zero<ASizeT>(); block < blocks; ++block)
        {
            starts.block(block * Float8::SIZE) *= Float8(perArea);
        }
    }

    Float PortalView::share() const noexcept
    {
        return perArea > Zero<Float>() ? EnvironmentPortals::sampleShare() : Zero<Float>();
    }

    Float3x8 PortalView::sample(const Float8& xiX, const Float8& xiY, Float8& densities) const noexcept
    {
        assert(perArea > Zero<Float>());
        // each lane's portal: as many as begin at or before its xi but the first (one without an area begins where
        // the next one does, and the last ones without at 1)
        auto indices = Zero<Float8>();
        for (auto index = One<ASizeT>(); index < portals->size(); ++index)
        {
            indices += select(xiX >= Float8(starts[index]), One<Float8>(), Zero<Float8>());
        }
        const auto at = convert<Int8>(indices);
        // the xi within the portal's share
        const auto within = clamp(
            (xiX - gather(starts.data(), at)) / (gather(areas.data(), at) * Float8(perArea)), Zero<Float8>(),
            One<Float8>()
        );
        if (!byBrightness)
        {
            // the rectified coordinates there
            const auto alpha = gather(lowAlpha.data(), at) + within * gather(extentAlpha.data(), at);
            const auto beta = gather(lowBeta.data(), at) + xiY * gather(extentBeta.data(), at);
            const auto directions = directionsOf(at, alpha, beta);
            densities = density(directions);
            return directions;
        }

        const auto* const tables = portals->tables();
        const auto tableStarts = gather(portals->tableStarts.data(), at);
        const auto fromU = gather(lowU.data(), at);
        const auto toU = gather(highU.data(), at);
        const auto fromV = gather(lowV.data(), at);
        const auto toV = gather(highV.data(), at);
        const auto one = One<Float8>();
        // The column: the brightness of the rectangle's part before a column is the difference of the sums at its
        // top and its bottom there, less that at the rectangle's start; the column where it passes the sample's
        // share of the rectangle's, by bisection between the columns around the rectangle
        const auto before = sumAt(tables, tableStarts, fromU, toV) - sumAt(tables, tableStarts, fromU, fromV);
        const auto share = within * gather(areas.data(), at) + before;
        const auto upTo = [&](const Float8& columns)
        {
            return sumAtColumn(tables, tableStarts, columns, toV) - sumAtColumn(tables, tableStarts, columns, fromV);
        };
        auto column = floor(fromU);
        auto beyond = ceil(toU);
        for (auto step = 0; step < Steps; ++step)
        {
            // (a rectangle of 30 columns is done after 5 steps)
            const auto open = beyond - column > one;
            if (!anyTrue(open))
            {
                break;
            }
            const auto middle = floor((column + beyond) * Half<Float8>());
            const auto further = open & !(upTo(middle) > share);
            const auto nearer = open & !further;
            column = select(further, middle, column);
            beyond = select(nearer, middle, beyond);
        }
        column = min(column, Float8(Cells - One<Float>()));
        // linear within the column, and within the rectangle
        const auto columnStart = upTo(column);
        const auto columnWhole = upTo(column + one) - columnStart;
        const auto u = clamp(
            column + select(columnWhole > Zero<Float8>(), (share - columnStart) / columnWhole, Half<Float8>()),
            max(column, fromU), min(column + one, toU)
        );
        // The row, along that column of the table alone: its cells' brightness before a row, less that before the
        // rectangle's start, against the other sample's share of the column's part in the rectangle
        const auto columnBefore = columnSumAt(tables, tableStarts, column, fromV);
        const auto rowShare = xiY * (columnSumAt(tables, tableStarts, column, toV) - columnBefore) + columnBefore;
        auto row = floor(fromV);
        auto above = ceil(toV);
        for (auto step = 0; step < Steps; ++step)
        {
            const auto open = above - row > one;
            if (!anyTrue(open))
            {
                break;
            }
            const auto middle = floor((row + above) * Half<Float8>());
            const auto further = open & !(columnSumAtRow(tables, tableStarts, column, middle) > rowShare);
            const auto nearer = open & !further;
            row = select(further, middle, row);
            above = select(nearer, middle, above);
        }
        row = min(row, Float8(Cells - One<Float>()));
        const auto rowStart = columnSumAtRow(tables, tableStarts, column, row);
        const auto rowWhole = columnSumAtRow(tables, tableStarts, column, row + one) - rowStart;
        const auto v = clamp(
            row + select(rowWhole > Zero<Float8>(), (rowShare - rowStart) / rowWhole, Half<Float8>()),
            max(row, fromV), min(row + one, toV)
        );
        const auto step = Float8(Pi<Float>() / Cells);
        const auto quarterTurn = Float8(Half<Float>() * Pi<Float>());
        const auto directions = directionsOf(at, u * step - quarterTurn, v * step - quarterTurn);
        densities = density(directions);
        return directions;
    }

    Float3x8 PortalView::directionsOf(const Int8& at, const Float8& alpha, const Float8& beta) const noexcept
    {
        // the direction (tan alpha, tan beta, 1) in the portal's frame, times both cosines (positive: the angles lie
        // within a quarter turn of the axis)
        Float8 sinAlpha, cosAlpha, sinBeta, cosBeta;
        sincos(alpha, sinAlpha, cosAlpha);
        sincos(beta, sinBeta, cosBeta);
        const auto axisU = Float3x8(
            gather(portals->axisUX.data(), at), gather(portals->axisUY.data(), at), gather(portals->axisUZ.data(), at)
        );
        const auto axisV = Float3x8(
            gather(portals->axisVX.data(), at), gather(portals->axisVY.data(), at), gather(portals->axisVZ.data(), at)
        );
        const auto portalNormal = Float3x8(
            gather(portals->normalX.data(), at), gather(portals->normalY.data(), at),
            gather(portals->normalZ.data(), at)
        );
        return normalize(
            axisU * (sinAlpha * cosBeta) + axisV * (cosAlpha * sinBeta) - portalNormal * (cosAlpha * cosBeta)
        );
    }

    Float8 PortalView::density(const Float3x8& directions) const noexcept
    {
        if (!(perArea > Zero<Float>()))
        {
            return Zero<Float8>();
        }
        // portal by portal (a hit sees few), 8 directions each: the direction in the portal's frame, inside its
        // rectangle where x and y per z are within its bounds
        auto sum = Zero<Float8>();
        for (auto index = Zero<ASizeT>(); index < portals->size(); ++index)
        {
            if (!(areas[index] > Zero<Float>()))
            {
                continue;
            }
            const auto alongZ =
                -dot(directions, Float3(portals->normalX[index], portals->normalY[index], portals->normalZ[index]));
            const auto alongX =
                dot(directions, Float3(portals->axisUX[index], portals->axisUY[index], portals->axisUZ[index]));
            const auto alongY =
                dot(directions, Float3(portals->axisVX[index], portals->axisVY[index], portals->axisVZ[index]));
            const auto inside = (alongZ > Zero<Float8>()) & (alongX >= Float8(lowX[index]) * alongZ)
                & (alongX <= Float8(highX[index]) * alongZ) & (alongY >= Float8(lowY[index]) * alongZ)
                & (alongY <= Float8(highY[index]) * alongZ);
            // (most directions pass no portal: the environment's own samples, the diffuse and glossy rays; a
            // branch, since a table's cell takes two arc tangents and four lookups)
            if (!anyTrue(inside))
            {
                continue;
            }
            // d^3 / ((1 + x^2) (1 + y^2)) of the unit direction
            const auto squaredZ = alongZ * alongZ;
            const auto perSolidAngle = alongZ / ((squaredZ + alongX * alongX) * (squaredZ + alongY * alongY));
            const auto weight =
                byBrightness
                    ? cellBrightness(portals->tables(), Float8(portals->tableStarts[index]), alongX, alongY, alongZ)
                    : One<Float8>();
            sum += select(inside, perSolidAngle * weight, Zero<Float8>());
        }
        return sum * Float8(perArea);
    }

    Float PortalView::density(const Float4& direction) const noexcept
    {
        if (!(perArea > Zero<Float>()))
        {
            return Zero<Float>();
        }
        // the portals in lanes
        const auto towards = convert<Float3>(direction);
        auto sum = Zero<Float8>();
        const auto blocks = blocksOf(*portals);
        for (auto block = Zero<ASizeT>(); block < blocks; ++block)
        {
            const auto first = block * Float8::SIZE;
            const auto alongZ = -dot(
                Float3x8(portals->normalX.block(first), portals->normalY.block(first), portals->normalZ.block(first)),
                towards
            );
            const auto alongX = dot(
                Float3x8(portals->axisUX.block(first), portals->axisUY.block(first), portals->axisUZ.block(first)),
                towards
            );
            const auto alongY = dot(
                Float3x8(portals->axisVX.block(first), portals->axisVY.block(first), portals->axisVZ.block(first)),
                towards
            );
            const auto inside = (alongZ > Zero<Float8>()) & (alongX >= lowX.block(first) * alongZ)
                & (alongX <= highX.block(first) * alongZ) & (alongY >= lowY.block(first) * alongZ)
                & (alongY <= highY.block(first) * alongZ);
            if (!anyTrue(inside))
            {
                continue;
            }
            const auto squaredZ = alongZ * alongZ;
            const auto perSolidAngle = alongZ / ((squaredZ + alongX * alongX) * (squaredZ + alongY * alongY));
            const auto weight =
                byBrightness
                    ? cellBrightness(portals->tables(), portals->tableStarts.block(first), alongX, alongY, alongZ)
                    : One<Float8>();
            sum += select(inside, perSolidAngle * weight, Zero<Float8>());
        }
        return horizontalSum(sum) * perArea;
    }
}
