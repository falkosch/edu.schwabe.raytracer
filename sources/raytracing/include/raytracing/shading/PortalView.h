#pragma once

#include "../common/LaneBlocks.h"
#include "EnvironmentPortals.h"

#include <vectorization.h>

namespace raytracer
{
    using namespace vectorization;

    // An environment light's portals as a point of a surface sees them: directions through them for the light's
    // shadow rays, and the density of any direction among them.
    //
    // In the frame of a portal at the point (x and y along its edges, z towards its plane), a direction (x, y, 1) / d
    // has the rectified coordinates alpha = atan x and beta = atan y (Bitterli, Novak and Jarosz 2015, "Portal-Masked
    // Environment Map Sampling"): the portal is a rectangle in them from any point. The directions are even in these
    // coordinates, which is close to even in solid angle (a solid angle per alpha and beta of
    // (1 + x^2) (1 + y^2) / d^3: 1 straight ahead, the cosine to the portal's normal along an axis), a portal by its
    // share of the rectangles' areas. So the density per solid angle of a direction is the sum, over the portals it
    // passes, of d^3 / ((1 + x^2) (1 + y^2)), per the sum of the areas.
    //
    // Where the portals have tables of the environment's brightness (EnvironmentPortals::hasTables), the directions
    // follow it instead (the paper's section 3): a portal by the brightness in its rectangle, four lookups of its
    // summed-area table read bilinearly (which is the sum over the cells' parts in a rectangle between them); alpha
    // by the brightness of the rectangle's columns (the table's column that holds the sample's share by bisection,
    // then linear within it), beta by the brightness along that column. The density per alpha and beta is then the
    // cell's brightness per the rectangles' sum, and per solid angle that times d^3 / ((1 + x^2) (1 + y^2)). A
    // point whose portals show no brightness sees none.
    //
    // A portal counts where the point lies in front of it (the side its normal points to), by the part of it above
    // the point's horizon: the rectangle around that part. A point behind any of the portals sees none: the
    // portals' fronts bound the room (the half-spaces of windows in several walls), and what lies outside it, in
    // front of one wall's plane but beside the room, would send its samples through a window it only sees from
    // the outside world (the Interior scene's forest).
    class PortalView
    {
    public:
        // No portals
        PortalView() noexcept;

        // The portals from the point of a surface with the unit shading normal
        PortalView(const EnvironmentPortals& portals, const Float4& point, const Float4& normal) noexcept;

        // The portals from a point in the air, which has no horizon
        PortalView(const EnvironmentPortals& portals, const Float4& point) noexcept;

        // The share of the light's samples that go through the portals: EnvironmentPortals::sampleShare where the
        // point sees any, else 0
        [[nodiscard]] Float share() const noexcept;

        // The unit directions of 8 samples for xi in [0, 1)^2, one per lane, and their densities per solid angle
        // (density's). Only where the point sees a portal (share() > 0).
        Float3x8 sample(const Float8& xiX, const Float8& xiY, Float8& densities) const noexcept;

        // The densities per solid angle of 8 unit directions among the portals' (0 for those that pass none), and of
        // one
        [[nodiscard]] Float8 density(const Float3x8& directions) const noexcept;
        [[nodiscard]] Float density(const Float4& direction) const noexcept;

    private:
        using PortalValues = LaneBlocks<EnvironmentPortals::MaxPortals>;

        const EnvironmentPortals* portals;
        // 1 per the sum of the portals' areas in rectified coordinates, or of their brightness (0: the point sees
        // none)
        Float perArea;
        // whether the directions follow the tables
        bool byBrightness;
        // Per portal, in the blocks that hold portals: its rectangle in its plane at distance 1 (the tangents of its
        // rectified bounds; low above high for a portal that doesn't count), its low rectified bounds and its extents
        // there, its area and where it begins in the areas' sum (per that sum)
        PortalValues lowX, highX, lowY, highY;
        PortalValues lowAlpha, extentAlpha, lowBeta, extentBeta;
        PortalValues areas, starts;
        // With tables: its rectangle in its table's cells (alpha and beta from -pi / 2 on, in cells), low and high
        PortalValues lowU, highU, lowV, highV;

        // The parts of the portals towards which the directions' cosines to the normal are above -allowance: 0 for a
        // surface's horizon, 1 with a normal of 0 for none
        PortalView(
            const EnvironmentPortals& portals, const Float4& point, const Float4& normal, Float allowance
        ) noexcept;

        // The directions (tan alpha, tan beta, 1) of the portals with the indices in their frames, unit
        [[nodiscard]] Float3x8 directionsOf(const Int8& at, const Float8& alpha, const Float8& beta) const noexcept;
    };
}
