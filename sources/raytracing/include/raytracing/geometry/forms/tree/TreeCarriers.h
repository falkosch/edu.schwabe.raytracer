#pragma once

#include "TreeStems.h"

#include <vectorization.h>

#include <vector>

namespace raytracer
{
    using namespace vectorization;

    // What the stems or the leaves of a tree's level grow on: the number of the stem among those of the level before
    // (a forked trunk's among the trunks; None for what stands on its own), and where along its whole length, from 0
    // at its base to 1 at its tip
    struct TreeCarriers
    {
        static constexpr Int None = -1;

        std::vector<Int, AlignedAllocator<Int, YMM_ALIGNMENT>> stems;
        TreeStems::Values places;

        // Room for as many, a multiple of 8, none of them on another stem yet
        void resize(const ASizeT count)
        {
            stems.assign(count, None);
            places.assign(count, Zero<Float>());
        }
    };
}
