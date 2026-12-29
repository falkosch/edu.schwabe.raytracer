#pragma once

#include "FogForm.h"
#include "FogSpans.h"
#include "FogVolume.h"
#include "FogVolumeLanes.h"
#include "WispNoise.h"

#include "raytracing/common/LaneBlocks.h"

#include <primitives.h>
#include <vectorization.h>

#include <array>
#include <memory>
#include <span>
#include <vector>

namespace raytracer
{
    using namespace vectorization;
    using namespace primitives;

    // The fog of a scene (SceneShader::setFog): up to MaxVolumes volumes, prepared for the rays. What a ray loses in it
    // has a closed form (FogVolumeLanes::opticalDepths), but for soft edges and wisps: their factor on the density is
    // the mean of UnevenPoints places along the ray, one in each stratum of the closed form's optical depth: its middle
    // for a soft edge alone, which is smooth, and shifted by the ray's own numbers for wisps, so that a ray meets the
    // same fog whichever thread takes it. That is a little biased (the light left is no linear function of the
    // density), but has little noise: ratio tracking (Novak, Selle and Jarosz 2014), which isn't biased, would take all
    // or twice the light from every twentieth ray through a fog of the depth 0.05.
    class Fog
    {
    public:
        static constexpr ASizeT MaxVolumes = Float3x8::SIZE_SOA;
        static constexpr ASizeT UnevenPoints = Float3x8::SIZE_SOA;

        // Beyond this optical depth nothing shows (1e-7 of the light): where a ray's way through the fog may end
        static constexpr auto MaxOpticalDepth = static_cast<Float>(16);

        // The first MaxVolumes visible ones of the volumes
        explicit Fog(std::span<const FogVolume> volumesIn);

        [[nodiscard]] ASizeT count() const noexcept;

        [[nodiscard]] const FogVolume& volume(ASizeT index) const noexcept;

        // All the volumes, one per lane, and one of them in every lane
        [[nodiscard]] const FogVolumeLanes& volumeLanes() const noexcept;
        [[nodiscard]] const FogVolumeLanes& lanesOf(ASizeT index) const noexcept;

        // The optical depth across a volume with bounds, about: along the shortest of its axes, or as high as it is
        // before it thins out. 0 without bounds
        [[nodiscard]] Float depthAcross(ASizeT index) const noexcept;

        // Whether the volume has a form; its parts of the ray then, with their optical depths, no farther than the
        // reach. The lanes have the box around it.
        [[nodiscard]] bool hasForm(ASizeT index) const noexcept;
        void crossForm(ASizeT index, const Ray& ray, Float reach, FogSpans& spansOut) const noexcept;

        // What the fog lets pass of the light along the ray up to the distance
        [[nodiscard]] Float transmittance(const Ray& ray, Float distance) const noexcept;

        // The same for 8 rays, one per lane
        [[nodiscard]] Float8
        transmittances(const Float3x8& origins, const Float3x8& directions, const Float8& distances) const noexcept;

        // The same with the wisps evened out: without their noise, and faster, as few volumes need places of the rays
        [[nodiscard]] Float8 smoothTransmittances(
            const Float3x8& origins, const Float3x8& directions, const Float8& distances
        ) const noexcept;

        // What the soft edge leaves of a volume's density at 8 points inside it
        [[nodiscard]] Float8 edgeShares(ASizeT index, const Float3x8& points) const noexcept;

        // What the soft edge and the wisps make of a volume's density at 8 points inside it (1 on average for wisps)
        [[nodiscard]] Float8 unevenShares(ASizeT index, const Float3x8& points) const noexcept;

        // Those shares along the part of the ray in the volume, a lane for each of UnevenPoints equal parts of the
        // optical depth without them. With wisps a little more than at their points: as much as lets the light pass
        // that the ray's own depth does, on average over the points' shifts (e^-x of a depth that is off either way is
        // too much on average)
        [[nodiscard]] Float8
        unevenShares(ASizeT index, const Ray& ray, Float from, Float opticalDepth) const noexcept;
        [[nodiscard]] Float8 unevenShares(ASizeT index, const Ray& ray, const FogSpans& spans) const noexcept;

        // What the soft edge alone leaves there, at the middles of those parts: no noise
        [[nodiscard]] Float8 edgeShares(ASizeT index, const Ray& ray, Float from, Float opticalDepth) const noexcept;
        [[nodiscard]] Float8 edgeShares(ASizeT index, const Ray& ray, const FogSpans& spans) const noexcept;

    private:
        std::vector<FogVolume> volumes;
        FogVolumeLanes all;
        std::array<FogVolumeLanes, MaxVolumes> each;
        // the wisps' noise per volume, null without
        std::array<std::unique_ptr<const WispNoise>, MaxVolumes> noises;
        // the volumes' forms, null without
        std::array<std::unique_ptr<const FogForm>, MaxVolumes> forms;
        LaneBlocks<MaxVolumes> depthsAcross;
        // whether any volume has a soft edge, wisps or a form: more than its lane's closed form
        bool special{};

        // The transmittances with the wisps or without
        template <bool WithWisps>
        [[nodiscard]] Float8
        passing(const Float3x8& origins, const Float3x8& directions, const Float8& distances) const noexcept;

        // The volume's optical depth along the ray where its lane's isn't all of it: a volume with a form (its lane's
        // is the box's, which ends at the distance `to`), with a soft edge or with wisps
        template <bool WithWisps>
        [[nodiscard]] Float
        specialDepth(ASizeT index, const Ray& ray, Float from, Float to, Float opticalDepth) const noexcept;

        // The points of the ray at the 8 distances
        [[nodiscard]] static Float3x8 pointsOf(const Ray& ray, const Float8& distances) noexcept;

        // The optical depths of the 8 places that unevenShares takes along a ray in the volume, shifted for the wisps
        // or the middles, and the shares there
        [[nodiscard]] Float8
        unevenPlaces(ASizeT index, const Ray& ray, Float opticalDepth, bool shifted) const noexcept;
        [[nodiscard]] Float8 unevenSharesAt(
            ASizeT index, const Ray& ray, const Float8& distances, Float opticalDepth
        ) const noexcept;
    };
}
