#pragma once

#include <vectorization.h>

namespace raytracer
{
    using namespace vectorization;

    // The index-th of count unit directions even over the sphere (Fibonacci's lattice)
    [[nodiscard]] Float4 spreadDirection(ASizeT index, ASizeT count) noexcept;
}
