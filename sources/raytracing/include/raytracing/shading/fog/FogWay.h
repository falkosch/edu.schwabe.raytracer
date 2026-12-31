#pragma once

#include "Fog.h"
#include "PortalShafts.h"

#include "raytracing/common/LaneBlocks.h"

#include <primitives.h>
#include <vectorization.h>

#include <array>

namespace raytracer
{
    using namespace vectorization;
    using namespace primitives;

    // A ray's way through a scene's fog: where along it there is any, what it lets pass, and its density at points of
    // the ray, 8 at a time
    class FogWay
    {
    public:
        // The parts of the ray with fog, cut wherever a volume or a part of its form begins or ends, in their order:
        // within each of them the density has no jump. Lanes beyond count hold empty ones
        struct Segments
        {
            // The segments beyond so many are one with the last, jumps and gaps included
            static constexpr ASizeT Capacity = 16;

            ASizeT count{};
            LaneBlocks<Capacity> froms;
            LaneBlocks<Capacity> tos;
            // the optical depth of each, and the share of the light from the ray's end that it takes
            LaneBlocks<Capacity> depths;
            LaneBlocks<Capacity> losses;
        };

        // The way of the ray up to its hit at the distance reach (the fog outlives it)
        FogWay(const Fog& fog, const Ray& ray, Float reach) noexcept;

        // Whether there is fog along the ray
        [[nodiscard]] bool isFoggy() const noexcept;

        // The part of the ray with fog, no farther than where it lets nothing pass any more (Fog::MaxOpticalDepth)
        [[nodiscard]] Float from() const noexcept;
        [[nodiscard]] Float to() const noexcept;

        // The segments, cut also at the bounds of a light's parts of the ray (none without any)
        [[nodiscard]] Segments segments(const PortalShafts* shafts = nullptr) const noexcept;

        // Where along the ray it has taken a half of what it takes of the light from the ray's end
        [[nodiscard]] Float middle() const noexcept;

        // What the fog lets pass of the light from the ray's end
        [[nodiscard]] Float transmittance() const noexcept;

        // The share of a volume in the optical depth
        [[nodiscard]] Float shareOf(ASizeT index) const noexcept;

        // How far the fog along the ray is a dense one, whose side away from a light lies in its own shadow: 1 where the
        // ray crosses a volume with bounds that are far for its density, else by the ray's own optical depth, from 0
        // to 1 by and by (what goes by it must have no edges where the fog has none)
        [[nodiscard]] Float denseness() const noexcept;

        // What the fog lets pass from the 8 distances along the ray to its origin
        [[nodiscard]] Float8 transmittances(const Float8& distances) const noexcept;

        // The same with the wisps evened out, to the origin and from the ray's end: without their noise
        [[nodiscard]] Float8 smoothTransmittances(const Float8& distances) const noexcept;
        [[nodiscard]] Float smoothTransmittance() const noexcept;

        // The density (per length) of a volume at the 8 distances, 0 outside it, with its soft edge but without wisps:
        // what the picks of the samples go by
        [[nodiscard]] Float8 smoothDensities(ASizeT index, const Float8& distances) const noexcept;

        // The same with its wisps
        [[nodiscard]] Float8 densities(ASizeT index, const Float8& distances) const noexcept;

    private:
        const Fog* fog;
        Ray ray;
        // the volumes' parts of the ray and their optical depths' shares, one per lane
        FogStretch stretches;
        Float8 shares;
        // where each volume's part ends for the samples: a fog that thins out with the height ends where nearly all of
        // its depth lies before (a ray into the sky has no end, and strata over all of it would miss the fog)
        Float8 reaches;
        Float begin;
        Float end;
        Float passing;
        Float smoothPassing;
        // an uneven volume's shares along its part (Fog::unevenShares) and the depth that each of them stands for;
        // written and read for those only
        std::array<Float8, Fog::MaxVolumes> unevenShares;
        std::array<Float, Fog::MaxVolumes> unevenDepths;
        UInt_32 unevenVolumes;
        // those of them with wisps, and those of these with a soft edge too, whose shares without the wisps are the
        // edge's (Fog::edgeShares; written and read for those only)
        UInt_32 wispyVolumes;
        UInt_32 wispyEdges;
        std::array<Float8, Fog::MaxVolumes> edgeShares;
        // the parts of the ray inside the volumes with a form (a bit each) that it crosses; written and read for those
        // only
        UInt_32 crossedForms;
        std::array<FogSpans, Fog::MaxVolumes> formSpans;

        [[nodiscard]] bool crossesForm(ASizeT index) const noexcept;

        // The optical depths to the 8 distances, of the volumes whose bits aren't in evenedOut with their soft edges
        // and wisps
        [[nodiscard]] Float8 opticalDepths(const Float8& distances, UInt_32 evenedOut) const noexcept;

        // How much of the volume's density counts at the 8 distances: 1 within it, 0 outside (FogSpans::sharesAt)
        [[nodiscard]] Float8 within(ASizeT index, const Float8& distances) const noexcept;

        // The 8 distances' points
        [[nodiscard]] Float3x8 points(const Float8& distances) const noexcept;
    };
}
