#include "raytracing/shading/PortalView.h"
#include "../../stdafx.h"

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
    }

    PortalView::PortalView() noexcept
        : portals(), perArea(), lowX(Uninitialized{}), highX(Uninitialized{}), lowY(Uninitialized{}),
          highY(Uninitialized{}), lowAlpha(Uninitialized{}), extentAlpha(Uninitialized{}), lowBeta(Uninitialized{}),
          extentBeta(Uninitialized{}), areas(Uninitialized{}), starts(Uninitialized{})
    {
    }

    PortalView::PortalView(const EnvironmentPortals& portalsIn, const Float4& point, const Float4& normal) noexcept
        : PortalView()
    {
        portals = &portalsIn;
        const auto from = Float3x8(convert<Float3>(point));
        const auto towards = convert<Float3>(normal);
        const auto blocks = blocksOf(portalsIn);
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
            const auto level = dot(portalNormal, towards);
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
            areas.block(first) = select(seen, alphas * betas, Zero<Float8>());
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
        // the xi within the portal's share, and the rectified coordinates there
        const auto within = clamp(
            (xiX - gather(starts.data(), at)) / (gather(areas.data(), at) * Float8(perArea)), Zero<Float8>(),
            One<Float8>()
        );
        const auto alpha = gather(lowAlpha.data(), at) + within * gather(extentAlpha.data(), at);
        const auto beta = gather(lowBeta.data(), at) + xiY * gather(extentBeta.data(), at);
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
        const auto directions = normalize(
            axisU * (sinAlpha * cosBeta) + axisV * (cosAlpha * sinBeta) - portalNormal * (cosAlpha * cosBeta)
        );
        densities = density(directions);
        return directions;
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
            // d^3 / ((1 + x^2) (1 + y^2)) of the unit direction
            const auto squaredZ = alongZ * alongZ;
            sum += select(
                inside, alongZ / ((squaredZ + alongX * alongX) * (squaredZ + alongY * alongY)), Zero<Float8>()
            );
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
            const auto squaredZ = alongZ * alongZ;
            sum += select(
                inside, alongZ / ((squaredZ + alongX * alongX) * (squaredZ + alongY * alongY)), Zero<Float8>()
            );
        }
        return horizontalSum(sum) * perArea;
    }
}
