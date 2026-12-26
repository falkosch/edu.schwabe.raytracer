#pragma once

#include "raytracing/common/LaneBlocks.h"

#include <vectorization.h>

namespace raytracer
{
    using namespace vectorization;

    struct FogVolumeLanes;

    // The parts of a ray inside a volume of fog with a form (FogForm), in their order along it, with the optical depth
    // up to each. 8 distances or depths along the ray are looked up at a time; the heights are the ray's origin's and
    // its direction's (y), alike in every lane, the lanes the volume's in every lane.
    struct FogSpans
    {
        // The parts beyond so many are one with the last: from its beginning to the end of all, gaps included, with
        // the density that they have on average there
        static constexpr ASizeT Capacity = 32;

        ASizeT count;

        // of all the parts together, without wisps
        Float opticalDepth;

        FogSpans() noexcept;

        // Adds a part beyond the last one
        void add(Float from, Float to) noexcept;

        // Sets the optical depths, once all the parts are added
        void measure(
            const FogVolumeLanes& volume, const Float8& originHeights, const Float8& directionHeights
        ) noexcept;

        // Where the first part begins and the last one ends; not for no parts
        [[nodiscard]] Float begin() const noexcept;
        [[nodiscard]] Float end() const noexcept;

        // The index-th part's bounds
        [[nodiscard]] Float fromOf(ASizeT index) const noexcept;
        [[nodiscard]] Float toOf(ASizeT index) const noexcept;

        // How much of the density counts at the distances: 1 in one of the parts, 0 outside them, the parts' share of
        // the way where the last is several
        [[nodiscard]] Float8 sharesAt(const Float8& distances) const noexcept;

        // The optical depths up to the distances
        [[nodiscard]] Float8 opticalDepthsTo(
            const FogVolumeLanes& volume, const Float8& originHeights, const Float8& directionHeights,
            const Float8& distances
        ) const noexcept;

        // The inverse: the distances where the optical depths are reached
        [[nodiscard]] Float8 distancesAt(
            const FogVolumeLanes& volume, const Float8& originHeights, const Float8& directionHeights,
            const Float8& depths
        ) const noexcept;

    private:
        LaneBlocks<Capacity> froms;
        LaneBlocks<Capacity> tos;
        // the optical depth of the parts before each
        LaneBlocks<Capacity> depthsBefore;
        // how long the parts in the last one are together, and per its length
        Float lastLength;
        Float lastShare;

        // The last part's share where it is the one a lane has reached
        [[nodiscard]] Float8 sharesFrom(const Float8::VectorBoolType& reachedLast) const noexcept;
    };
}
