#include "raytracing/shading/EnvironmentPortals.h"
#include "../../stdafx.h"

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

    bool EnvironmentPortals::empty() const noexcept
    {
        return count == Zero<ASizeT>();
    }

    ASizeT EnvironmentPortals::size() const noexcept
    {
        return count;
    }
}
