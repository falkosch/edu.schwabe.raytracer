#pragma once

#include <vectorization.h>

namespace raytracer
{
    using namespace vectorization;

    // Where a plant stands on a landscape: its foot on the ground (w 1), its turn around the y axis in degrees, its size,
    // its kind (the index of its PlantSpread) and which of that kind's variants it is
    struct PlantPlace
    {
        Float4 position;
        Float turn{};
        Float size{};
        UInt_32 kind{};
        UInt_32 variant{};
    };
}
