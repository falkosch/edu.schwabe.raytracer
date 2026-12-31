#pragma once

#include "WaterMotion.h"
#include "WaveConditions.h"

#include <vectorization.h>

#include <vector>

namespace raytracer
{
    using namespace vectorization;

    // The surface of water under a wind, over the scene's horizontal plane (x, z): a sum of waves that a seed draws
    // from the wind's spectrum (WaveSpectrum), 16 of each octave from the longest to the ripples, each with its length,
    // direction and phase, which run on with the time as fast as their length lets them. So it never repeats, and what
    // a ray is too wide to see is known: the waves smaller than it fade from the slope, and what they had of it is
    // roughness (hiddenSlopes; Bruneton et al. 2010, "Real-time Realistic Ocean Lighting using Seamless Transitions
    // from Geometry to BRDF").
    // Each wave moves the water in circles: up and down and as far to and fro, towards the crests, so that these are
    // sharp and the troughs between them wide and flat (Pierson 1961; Nouguier et al. 2009, "Choppy wave model for
    // nonlinear gravity waves"; Tessendorf 2001). A place's height is that of the water that has come there (restOf)
    class WaterWaves
    {
    public:
        explicit WaterWaves(const WaveConditions& conditions);

        // The slope along x and z (rise over run, in these components) and the height in w (the scene's units), at a
        // point of the scene seen by a ray that is as wide there (the scene's units)
        [[nodiscard]] Float4 at(const Float4& point, Float width) const noexcept;

        // Where the water that is at a point now is in still water (its y as given), up to a small rest: motionOf tells
        // where it is exactly
        [[nodiscard]] Float4 restOf(const Float4& point, Float width) const noexcept;

        // Where the water from a point of still water is
        [[nodiscard]] WaterMotion motionOf(const Float4& rest, Float width) const noexcept;

        // The same with the highest waves and those down to a third of their length alone, which make up nearly all of
        // the heights, for a fraction of the work: for rays that need no more (shadows)
        [[nodiscard]] WaterMotion largeMotionOf(const Float4& rest) const noexcept;
        [[nodiscard]] Float4 largeRestOf(const Float4& point) const noexcept;
        [[nodiscard]] Float largeSlopes() const noexcept;

        // How much closer the waves that break with foam have brought the water from a point of still water, seconds
        // ago: the share by which its area had shrunk (WaterMotion::area, without what the waves do to each other).
        // The mean square of what a ray of the width doesn't see of it: at an endless one that of all
        [[nodiscard]] Float8 crowdingAt(const Float4& rest, Float width, const Float8& ago) const noexcept;
        [[nodiscard]] Float hiddenCrowding(Float width) const noexcept;

        // The mean square of the slopes that a ray of the width sees, from the numbers of the waves alone: a guess for
        // little work
        [[nodiscard]] Float shownSlopes(Float width) const noexcept;

        // The mean square of the slopes that a ray of the width doesn't see: at 0 those of no wave, for a wide one
        // those of all
        [[nodiscard]] Float hiddenSlopes(Float width) const noexcept;

        // Four times the heights' deviation, as sailors count the waves' height (the scene's units)
        [[nodiscard]] Float significantHeight() const noexcept;

        [[nodiscard]] Float getUnitsPerMeter() const noexcept;

        // How far above and below the still water's level the waves reach, but for one place in millions
        [[nodiscard]] Float highest() const noexcept;

        // The length of the highest waves (the scene's units), 0 without any
        [[nodiscard]] Float highestLength() const noexcept;

    private:
        // 8 waves beside each other in length: where they run, a unit vector, their numbers per unit of the scene,
        // their amplitudes, how far they move the water to and fro per that, where they are at the scene's middle now
        // (radians), and how fast they run on (radians per second)
        struct Block
        {
            Float8 towardsX;
            Float8 towardsZ;
            Float8 number;
            Float8 amplitude;
            Float8 sway;
            Float8 phase;
            Float8 frequency;
        };

        // Where the first count blocks have moved the water from a point of still water
        [[nodiscard]] WaterMotion motionBy(const Float4& rest, Float width, ASizeT count) const noexcept;

        // How far the first count blocks have moved the water from a point of still water, along x and z
        [[nodiscard]] Float4 swayAt(const Float4& rest, Float width, ASizeT count) const noexcept;

        // The share of the waves' amplitudes that a width leaves
        [[nodiscard]] static Float8 shown(const Block& block, Float width) noexcept;

        // From the longest waves to the shortest
        std::vector<Block, AlignedAllocator<Block>> blocks;
        // The mean square slope of each block and all after it
        std::vector<Float> slopesFrom;
        // How many blocks have the large waves, how many move the water by much, how many by any that shows, and how
        // many are long enough to foam
        ASizeT largest{};
        ASizeT farthest{};
        ASizeT swaying{};
        ASizeT foaming{};
        // How much lower the water would lie on average, as the wide troughs take more of the area than the crests
        Float sunk{};
        Float peakLength{};
        Float reach{};
        Float unitsPerMeter{One<Float>()};
    };
}
