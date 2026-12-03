#pragma once

#include "SlabSolid.h"

namespace raytracer
{
    // A regular octahedron with its corners on the axes at the distance 1
    struct Octahedron : SlabSolid
    {
        Octahedron();

        ~Octahedron() override;
    };
}
