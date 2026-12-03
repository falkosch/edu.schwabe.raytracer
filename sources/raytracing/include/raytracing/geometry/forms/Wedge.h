#pragma once

#include "SlabSolid.h"

namespace raytracer
{
    // A ramp: the half of the box from -1 to 1 below the slope from the top of its -x side to the bottom of its +x
    // side, a right-angled triangle along z
    struct Wedge : SlabSolid
    {
        Wedge();

        ~Wedge() override;
    };
}
