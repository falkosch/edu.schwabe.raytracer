#pragma once

#include "LaneVectors.h"
#include "StemHabit.h"
#include "StemStart.h"

#include <vectorization.h>

#include <vector>

namespace raytracer
{
    using namespace vectorization;

    // The stems of one level of a tree, its trunks or the branches on one level of others: their middle lines as points
    // (rings) from base to tip, as many for each. Grown 8 at a time
    class TreeStems
    {
    public:
        using Values = LaneVectors::Values;

        // spacing: the exponent that puts the rings closer to the base (1: evenly)
        TreeStems(ASizeT count, UInt_32 segments, UInt_32 sides, Float spacing = One<Float>());

        // The 8 stems from first on, a multiple of 8, as they begin; those past the count don't show
        void begin(ASizeT first, const StemStart& start) noexcept;

        // Lets them grow: their directions turn from ring to ring
        void grow(ASizeT first, const StemHabit& habit) noexcept;

        // Begins the stem that the fork of that number splits off another one, which has grown: it goes on from there
        // to where its tip would be, turned away from it to the other side
        void beginFork(ASizeT stem, ASizeT from, UInt_32 fork, const StemHabit& habit) noexcept;

        [[nodiscard]] ASizeT getCount() const noexcept;
        [[nodiscard]] ASizeT getStride() const noexcept;
        [[nodiscard]] UInt_32 getSegments() const noexcept;
        [[nodiscard]] UInt_32 getSides() const noexcept;
        [[nodiscard]] Float getSpacing() const noexcept;
        // The rings' places along a stem, 0 at its base to 1 at its tip
        [[nodiscard]] const Values& getShares() const noexcept;

        // Per stem
        [[nodiscard]] const std::vector<UInt_32>& getSeeds() const noexcept;
        [[nodiscard]] const Values& getLengths() const noexcept;
        [[nodiscard]] const Values& getVigors() const noexcept;
        [[nodiscard]] const Values& getRadii() const noexcept;
        // Where along the whole length it begins: 0 but for what a fork split off
        [[nodiscard]] const Values& getStarts() const noexcept;

        // Per ring and stem: ring * getStride() + stem. The middle line's points, its direction there, the upper side
        // across it, and the radius
        [[nodiscard]] const LaneVectors& getPoints() const noexcept;
        [[nodiscard]] const LaneVectors& getDirections() const noexcept;
        [[nodiscard]] const LaneVectors& getUppers() const noexcept;
        [[nodiscard]] const Values& getRingRadii() const noexcept;

    private:
        ASizeT count{};
        ASizeT stride{};
        UInt_32 segments{};
        UInt_32 sides{};
        Float spacing{};
        Values shares;
        std::vector<UInt_32> seeds;
        Values lengths;
        Values vigors;
        Values radii;
        Values starts;
        // The first fork at which a stem divides itself
        Values nextForks;
        LaneVectors points;
        LaneVectors directions;
        LaneVectors uppers;
        Values ringRadii;
    };
}
