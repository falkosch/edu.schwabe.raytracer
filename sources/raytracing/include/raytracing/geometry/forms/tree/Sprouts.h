#pragma once

#include "TreeStems.h"

#include <vectorization.h>

#include <vector>

namespace raytracer
{
    using namespace vectorization;

    // What grows on the stems of a level, branches or leaves, one after the other along each stem
    class Sprouts
    {
    public:
        // count: how many on a stem at most, fewer on short ones and on what a fork split off, by the part of it past
        // the bare share. No more than most in all: beyond it, each stem gets fewer. share: how many of them are there,
        // drawn for each
        Sprouts(const TreeStems& stems, UInt_32 count, Float bare, ASizeT most, Float share = One<Float>());

        [[nodiscard]] ASizeT getCount() const noexcept;
        // Whether there would have been more than most
        [[nodiscard]] bool isLimited() const noexcept;

        // Of the 8 from first on, a multiple of 8 (the last one again past the count): the stem that each grows on, its
        // number on it and how many there are, and its seed
        Int8 stemsAt(ASizeT first) const noexcept;
        Float8 numbersAt(ASizeT first) const noexcept;
        Float8 countsAt(ASizeT first) const noexcept;
        UInt8_32 seedsAt(ASizeT first) const noexcept;

    private:
        ASizeT count{};
        bool limited{};
        std::vector<Int, AlignedAllocator<Int, YMM_ALIGNMENT>> stems;
        TreeStems::Values numbers;
        TreeStems::Values counts;
        std::vector<UInt_32> seeds;
    };
}
