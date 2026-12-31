#pragma once

#include "FogLight.h"
#include "FogWay.h"

#include "raytracing/common/LaneBlocks.h"

#include <vectorization.h>

#include <array>
#include <span>

namespace raytracer
{
    using namespace vectorization;

    // What a light brings to a ray through the fog, about: the part of the ray it reaches in 8 or 16 strata, each with
    // its light without shadows. The samples of the ray's fog are picked by it: a light, a stratum of it and a place in
    // the stratum, each stratum as often as its share of all the rows' light.
    //
    // No stratum goes over a jump of the density: each of the ray's segments (FogWay::segments) has at least one, the
    // others go to the segments by the light that these bring, about. A stratum that lay half in a fog and half in a
    // gap or in another fog was weighed by its middle, on one side of the jump, and the samples on the other side were
    // up to 20 times too bright: specks wherever fogs or the parts of a form meet.
    //
    // Within a segment the strata are even in what varies more over it (Kulla and Fajardo 2012, "Importance Sampling
    // Techniques for Path Tracing in Participating Media"): the light's falloff by the squared distance, then in the
    // angle under which the light sees the ray (equi-angular sampling, whose density cancels the falloff), or what the
    // fog lets pass, then in the transmittance of an even fog of the segment's depth, as always for a distant light. In
    // a dense fog, the samples at the front of a stratum even in the angle were as many times too bright as the fog
    // lets less pass at its middle. Within a stratum the samples spread evenly in the same.
    struct FogRow
    {
        // The most strata, and those of a ray without any jump
        static constexpr ASizeT MaxStrata = FogWay::Segments::Capacity;
        static constexpr ASizeT EvenStrata = Float8::SIZE;

        // the light (in FogContext::lights)
        const FogLight* light;

        ASizeT strata{};

        // each stratum's light, and their sum: 0 for a light that doesn't reach the ray
        LaneBlocks<MaxStrata> weights;
        Float sum{};

        // The strata of a distant light that lie in no shaft of a portal (bits), and their part of the sum: a light that
        // probably doesn't reach them (PortalShafts)
        UInt_32 doubtful{};
        Float doubtfulSum{};

        // How much of its light counts (fade)
        Float part{One<Float>()};

        // Takes a part of the light, in the weights and in what is expected: the samples' light has to take it too
        void fade(Float partIn) noexcept;

        // Limits the doubtful strata's part of the sum
        void limitDoubtful(Float most) noexcept;

        // the sum for the light's brightness in place of its power (FogScattering::expected)
        Float expected{};

        // The distances for 8 values of the variable, one per lane, each within its lane's stratum; and how far along
        // the ray a step of the variable takes there (the inverse of the density)
        struct Places
        {
            Float8 distances;
            Float8 steps;
        };

        // Strata's parameters side by side: 8 samples' at once. The way from a stratum's variable, 0 to 1, to the
        // distance along the ray: begin + tan(angle) * scale with the angle from first over range, or where the scale
        // is less than 0, minus the segment's density, begin + ln(1 - share) / scale with the share from first over
        // range
        struct Lanes
        {
            Float8 begins;
            Float8 scales;
            Float8 firsts;
            Float8 ranges;

            void set(ASizeT lane, const FogRow& row, ASizeT stratum) noexcept;

            [[nodiscard]] Places at(const Float8& variables) const noexcept;
        };

        // The row of the light for the ray, whose way through the fog is given with its segments; albedos: each
        // volume's mean share of scattered light; dense: how much the fog on the light's way to the strata counts for
        // their weights (FogWay::denseness), 0 without it, which is several times faster
        FogRow(
            const FogLight& light, const Fog& fog, const FogWay& way, const FogWay::Segments& segments, const Ray& ray,
            std::span<const Float> albedos, Float dense
        ) noexcept;

        // The same with the segments cut at the shafts of the light's portals
        FogRow(
            const FogLight& light, const Fog& fog, const FogWay& way, const PortalShafts& shafts, const Ray& ray,
            std::span<const Float> albedos, Float dense
        ) noexcept;

        // The brightest of so many strata from the first on, and all their light per its own: what a point in it counts
        // for all of them
        struct Brightest
        {
            ASizeT stratum;
            Float weight;
        };

        [[nodiscard]] Brightest brightestOf(ASizeT firstStratum, ASizeT count) const noexcept;

        // The middles of 8 strata, from the first on (a multiple of 8)
        [[nodiscard]] Places middles(ASizeT firstStratum) const noexcept;

    private:
        // the strata's parameters (Lanes), each as many as the row has
        LaneBlocks<MaxStrata> begins;
        LaneBlocks<MaxStrata> scales;
        LaneBlocks<MaxStrata> firsts;
        LaneBlocks<MaxStrata> ranges;

        FogRow(
            const FogLight& light, const Fog& fog, const FogWay& way, const FogWay::Segments& segments,
            const PortalShafts* shafts, const Ray& ray, std::span<const Float> albedos, Float dense
        ) noexcept;

        // How many strata each of the segments takes, by the light that they bring, about: none one without any
        [[nodiscard]] static std::array<ASizeT, FogWay::Segments::Capacity>
        share(const LaneBlocks<FogWay::Segments::Capacity>& brought, ASizeT count, ASizeT& strata) noexcept;
    };
}
