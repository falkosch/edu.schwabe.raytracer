#pragma once

#include <vectorization.h>

namespace raytracer
{
    using namespace vectorization;

    // How the stems of one level grow from where they begin, as the parameters say (TreeBranches, TreeParameters)
    struct StemHabit
    {
        Float bend{};
        // In radians
        Float wobble{};
        // The trunks'
        Float flare{};
        UInt_32 forks{};
        // Where the first fork is, as a share of the length, and how far the next ones are apart
        Float firstFork{};
        Float forkDistance{};
        // Half the angle between the two, in radians
        Float forkAngle{};
    };
}
