#pragma once

#include "../common/LaneBlocks.h"
#include "EnvironmentPortal.h"

#include <span>
#include <vectorization.h>

namespace raytracer
{
    using namespace vectorization;

    // A scene's portals of its environment light, component-wise in lanes: what a hit's PortalView takes 8 portals
    // at a time, and its samples by the portals' indices
    class EnvironmentPortals
    {
    public:
        // The most portals of a scene (a hit's view keeps a few values of each on the stack): the first ones count
        static constexpr ASizeT MaxPortals = 32;

        // The share of the light's samples (of those that aren't its peaks') that go through the portals a hit sees,
        // the others by the environment's brightness: the density of a direction is that mixture of the two, so
        // a hit outside a room, or with a portal missing, keeps its light. Half: a hit in a room takes twice the
        // noise of all samples through the portals, one outside that sees a portal from its front too
        [[nodiscard]] static Float sampleShare() noexcept;

        // None
        EnvironmentPortals() noexcept;

        explicit EnvironmentPortals(std::span<const EnvironmentPortal> portals) noexcept;

        [[nodiscard]] bool empty() const noexcept;
        [[nodiscard]] ASizeT size() const noexcept;

        // The portals' centers, edge directions, normals and half sizes, one portal per lane (zeros beyond the last)
        LaneBlocks<MaxPortals> centerX, centerY, centerZ;
        LaneBlocks<MaxPortals> axisUX, axisUY, axisUZ;
        LaneBlocks<MaxPortals> axisVX, axisVY, axisVZ;
        LaneBlocks<MaxPortals> normalX, normalY, normalZ;
        LaneBlocks<MaxPortals> halfWidths, halfHeights;

    private:
        ASizeT count;
    };
}
