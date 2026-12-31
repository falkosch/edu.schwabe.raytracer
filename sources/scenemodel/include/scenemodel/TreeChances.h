#pragma once

#include <vectorization.h>

namespace scenemodel
{
    using namespace vectorization;

    // How one tree among many differs from its kind when a storm comes: factors of how well its roots hold (deep or
    // shallow ground), of its trunk's strength (rot in its heart) and of the wind that it gets, 1 each for a tree on
    // its own; and the seed of what else is left to chance
    struct TreeChances
    {
        UInt_32 seed{1};
        Float hold{One<Float>()};
        Float strength{One<Float>()};
        Float wind{One<Float>()};

        // Those of a tree of the seed in a wood
        [[nodiscard]] static TreeChances of(UInt_32 seed) noexcept;
    };
}
