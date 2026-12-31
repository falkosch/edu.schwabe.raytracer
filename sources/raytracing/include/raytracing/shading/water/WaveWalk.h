#pragma once

#include "WaterWaves.h"
#include "WaveCrossing.h"

#include <primitives.h>

#include <optional>

namespace raytracer
{
    using namespace vectorization;
    using namespace primitives;

    // Finds where a ray goes through the surface of water with waves (WaterWaves): in steps as long as the gap to the
    // surface allows by how steep the waves are. A ray that is steeper than they are meets them once. It takes the
    // waves that show by their height in what it sees: those much smaller than its width are left to the normals
    class WaveWalk
    {
    public:
        // ray: a unit direction in the scene, its origin's y from the still water's level; width, spread: as the ray's
        // (RayCast), both 0 for a ray without a width, of which there are many: it takes the large waves alone, and
        // none where its origin was seen by a ray of the width seenBy that is too wide for those
        WaveWalk(const WaterWaves& waves, const Ray& ray, Float width, Float spread, Float seenBy) noexcept;

        // Whether the ray is over the water there
        [[nodiscard]] bool isAbove(Float distance) noexcept;

        // How the water lies under or over the ray there
        [[nodiscard]] Float4 slopesAt(Float distance) noexcept;

        // The first crossing from a distance on up to another, of a ray that is over the water there or under it.
        // fromSurface: it starts on the surface itself, which other widths may have a little higher or lower
        [[nodiscard]] std::optional<WaveCrossing>
        next(Float from, Float to, bool above, bool fromSurface) noexcept;

    private:
        // The ray's height over the water at a distance, and the slope of the water there
        struct Gap
        {
            Float height;
            Float4 slopes;
        };

        [[nodiscard]] Float widthAt(Float distance) const noexcept;
        // seen: the width whose waves it takes (widthAt), or a wider one for a first look
        [[nodiscard]] Gap gapAt(Float distance, Float seen) noexcept;

        // Where the gap closes between two distances, the ray on its side of the water at the first and not at the
        // second, with these gaps
        [[nodiscard]] WaveCrossing closing(Float from, Float gapFrom, Float to, Gap gapTo, Float side) noexcept;

        // the steepest slope that it reckons with where it takes the waves of a width
        [[nodiscard]] Float steepestOf(Float seen) const noexcept;

        const WaterWaves& waves;
        Float4 origin;
        Float4 direction;
        Float width;
        Float spread;
        // whether it has none, and what it then sees in place of a width's (widthAt)
        bool large;
        Float seenByLarge;
        // whether it sees no waves at all
        bool still;
        // how far the ray goes over the level per its length
        Float across;
        // how far the waves have moved the water where the ray was last: near by they do about as much
        Float4 sway;
        bool swayKnown{};
    };
}
