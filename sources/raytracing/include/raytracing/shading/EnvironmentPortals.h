#pragma once

#include "../common/LaneBlocks.h"
#include "EnvironmentPortal.h"

#include <functional>
#include <span>
#include <vector>
#include <vectorization.h>

namespace raytracer
{
    using namespace vectorization;

    // A scene's portals of its environment light, component-wise in lanes: what a hit's PortalView takes 8 portals
    // at a time, and its samples by the portals' indices.
    //
    // With the environment's brightness, each portal has a table of it in its rectified coordinates (Bitterli, Novak
    // and Jarosz 2015, "Portal-Masked Environment Map Sampling", sections 2 and 3: in the portal's frame a direction
    // (x, y, 1) / d has alpha = atan x and beta = atan y, and the portal is a rectangle in them from any point): the
    // brightness towards each cell of TableCells x TableCells over the half-space behind the portal, times the solid
    // angle per alpha and beta there, (1 + x^2) (1 + y^2) / d^3 (their equation 7), as a summed-area table, so that
    // the brightness within any rectangle is four lookups. Portals of one frame share a table. A hit's view picks
    // its portals by the brightness seen through each and its directions by the brightness within the rectangle.
    class EnvironmentPortals
    {
    public:
        // The cells of a table along alpha and along beta, each pi / TableCells wide
        static constexpr ASizeT TableCells = 256;
        // The values of a summed-area table: the sums up to each cell corner
        static constexpr ASizeT TableValues = (TableCells + 1) * (TableCells + 1);

        // The environment's brightness towards 8 unit directions of the world (any measure in proportion to the
        // light the shadow rays through the portals are to find; called by several threads at once)
        using Brightness = std::function<Float8(const Float3x8&)>;

        // The most portals of a scene (a hit's view keeps a few values of each on the stack): the first ones count
        static constexpr ASizeT MaxPortals = 32;

        // The share of the light's samples (of those that aren't its peaks') that go through the portals a hit sees,
        // the others by the environment's brightness: the density of a direction is that mixture of the two, so
        // a hit outside a room, or with a portal missing, keeps its light. Half: a hit in a room takes twice the
        // noise of all samples through the portals, one outside that sees a portal from its front too
        [[nodiscard]] static Float sampleShare() noexcept;

        // None
        EnvironmentPortals() noexcept;

        // Portals without tables: a hit's directions through them are even in the rectified coordinates
        explicit EnvironmentPortals(std::span<const EnvironmentPortal> portals) noexcept;

        // Portals with the tables of the brightness (none where it is null)
        EnvironmentPortals(std::span<const EnvironmentPortal> portals, const Brightness& brightness);

        // Whether the portals have tables
        [[nodiscard]] bool hasTables() const noexcept;

        // The summed-area tables one after the other, TableValues each: the value at column i and row j of a table,
        // at j * (TableCells + 1) + i, is the brightness of the cells before column i and row j (alpha and beta from
        // -pi / 2 on), per the table's whole (all 0 for a table without light)
        [[nodiscard]] const Float* tables() const noexcept;

        // Where each portal's table begins in tables() (whole numbers, as floats for the gathers)
        LaneBlocks<MaxPortals> tableStarts;

        [[nodiscard]] bool empty() const noexcept;
        [[nodiscard]] ASizeT size() const noexcept;

        // About the share of all directions that lead from 8 points in the air through the portals, within some 15 % of
        // a portal's solid angle in front of it; 1 for a point behind any of them, which PortalView
        // takes as outside of the room
        [[nodiscard]] Float8 seenShares(const Float3x8& points) const noexcept;

        // The portals' centers, edge directions, normals and half sizes, one portal per lane (zeros beyond the last)
        LaneBlocks<MaxPortals> centerX, centerY, centerZ;
        LaneBlocks<MaxPortals> axisUX, axisUY, axisUZ;
        LaneBlocks<MaxPortals> axisVX, axisVY, axisVZ;
        LaneBlocks<MaxPortals> normalX, normalY, normalZ;
        LaneBlocks<MaxPortals> halfWidths, halfHeights;

    private:
        ASizeT count;
        std::vector<Float> tableSums;
    };
}
