#pragma once

#include "FogStretch.h"

#include <vectorization.h>

namespace raytracer
{
    using namespace vectorization;

    struct FogVolume;

    // Volumes of fog in SIMD lanes: 8 different ones (one ray through all of a scene's volumes at once), or one of them
    // in every lane (8 rays, or 8 points of a ray, in that volume). Rays and points are given per lane. A volume with
    // a form comes as the box around it (FogForm::boxOf).
    struct FogVolumeLanes
    {
        // the density at full strength (1 / distance), 0 for a lane without a volume
        Float8 extinctions;

        // ground mist: the base height, the falloff per unit of height and its inverse (both 0 without)
        Float8 baseHeights;
        Float8 falloffRates;
        Float8 falloffHeights;

        // the way into the volume's own space, where it is the cube from -1 to 1 or the unit sphere: the middle, and
        // the axes per their half sizes
        Float3x8 centers;
        Float3x8 axesU;
        Float3x8 axesV;
        Float3x8 axesW;

        // 1 / softness, 0 for a hard edge
        Float8 edgeRates;

        // 1 for the lanes of a shape, else 0
        Float8 boxes;
        Float8 ellipsoids;

        // whether any lane has bounds, a falloff or a soft edge: the rest skips that part
        bool bounded{};
        bool falling{};
        bool softEdged{};

        // Puts the volume into the lane
        void set(ASizeT lane, const FogVolume& volume) noexcept;

        // The volume of one lane in all of them
        [[nodiscard]] FogVolumeLanes broadcast(ASizeT lane) const noexcept;

        // The parts of the rays within the volumes, no farther than their reaches
        [[nodiscard]] FogStretch
        cross(const Float3x8& origins, const Float3x8& directions, const Float8& reaches) const noexcept;

        // The optical depths of the rays' parts, 0 for an empty one: the integral of the density without the soft edge
        // and the wisps, in closed form (Wenzel 2006 for the falloff with the height)
        [[nodiscard]] Float8 opticalDepths(
            const Float8& originHeights, const Float8& directionHeights, const FogStretch& stretch
        ) const noexcept;

        // The inverse: the distances along the rays where the optical depths from `from` on are reached
        [[nodiscard]] Float8 distancesAt(
            const Float8& originHeights, const Float8& directionHeights, const Float8& from, const Float8& depths
        ) const noexcept;

        // What the height leaves of the density at 8 heights (y)
        [[nodiscard]] Float8 heightShares(const Float8& heights) const noexcept;

        // What a soft edge leaves at 8 depths into its volume, per the part that it thins out over: from 0 at the
        // bounds to 1 where the soft part ends, level at both
        [[nodiscard]] static Float8 softEdge(const Float8& depths) noexcept;

        // What the soft edge leaves at 8 points inside the volumes
        [[nodiscard]] Float8 edgeShares(const Float3x8& points) const noexcept;

    private:
        // A vector's coordinates in the volumes' own spaces
        [[nodiscard]] Float3x8 inside(const Float3x8& vectors) const noexcept;
    };
}
