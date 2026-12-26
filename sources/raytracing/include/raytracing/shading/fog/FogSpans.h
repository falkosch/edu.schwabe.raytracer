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
        // What lies beyond so many parts is left out
        static constexpr ASizeT Capacity = 32;

        ASizeT count;

        // of all the parts together, without wisps
        Float opticalDepth;

        FogSpans() noexcept;

        // Adds a part beyond the last one, unless it is full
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

        // Which distances lie in one of the parts
        [[nodiscard]] Float8::VectorBoolType contain(const Float8& distances) const noexcept;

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
    };
}
