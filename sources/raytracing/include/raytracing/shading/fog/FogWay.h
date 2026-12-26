#pragma once

#include "Fog.h"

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

        [[nodiscard]] Segments segments() const noexcept;

        // What the fog lets pass of the light from the ray's end
        [[nodiscard]] Float transmittance() const noexcept;

        // The share of a volume in the optical depth
        [[nodiscard]] Float shareOf(ASizeT index) const noexcept;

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
        // those of them with wisps
        UInt_32 wispyVolumes;
        // the parts of the ray inside the volumes with a form (a bit each) that it crosses; written and read for those
        // only
        UInt_32 crossedForms;
        std::array<FogSpans, Fog::MaxVolumes> formSpans;

        [[nodiscard]] bool crossesForm(ASizeT index) const noexcept;

        // The optical depths to the 8 distances, of the volumes whose bits aren't in evenedOut with their soft edges
        // and wisps
        [[nodiscard]] Float8 opticalDepths(const Float8& distances, UInt_32 evenedOut) const noexcept;

        // Which of the 8 distances lie in the volume
        [[nodiscard]] Float8::VectorBoolType within(ASizeT index, const Float8& distances) const noexcept;

        // The 8 distances' points
        [[nodiscard]] Float3x8 points(const Float8& distances) const noexcept;
    };
}
