#pragma once

#include <vectorization.h>

namespace raytracer
{
    using namespace vectorization;

    // A bracket fungus on a trunk (growBrackets): half of a round shelf, level wherever the trunk leans
    struct TreeBracket
    {
        // The middle of the round, a little within the bark (w = 1), and the level way out of it (w = 0)
        Float4 middle;
        Float4 outwards;
        Float radius{};
        // How far it rises over its rim at the bark
        Float thickness{};
    };
}
