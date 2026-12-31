#pragma once

#include <vectorization.h>

namespace raytracer
{
    using namespace vectorization;

    // Where and how 8 stems (trunks, branches) begin
    struct StemStart
    {
        UInt8_32 seeds;
        Float3x8 point;
        // Their direction, and the side of them that is up, across it; both of length 1
        Float3x8 along;
        Float3x8 upper;
        // Their length from base to tip, and as a share of the most that such a stem has
        Float8 length;
        Float8 vigor;
        // Their radius at the base; it shrinks evenly to nothing at the tip
        Float8 radius;
    };
}
