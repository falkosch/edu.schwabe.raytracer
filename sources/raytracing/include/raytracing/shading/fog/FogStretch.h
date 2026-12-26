#pragma once

#include <vectorization.h>

namespace raytracer
{
    using namespace vectorization;

    // The part of a ray inside a volume of fog, one per lane: the distances from the ray's origin where it begins and
    // ends; to isn't beyond from where the ray misses the volume
    struct FogStretch
    {
        Float8 from;
        Float8 to;
    };
}
