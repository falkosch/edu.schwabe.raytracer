#pragma once

#include "TreeStems.h"

#include <vectorization.h>

namespace raytracer
{
    using namespace vectorization;

    // Between which two rings places along 8 stems lie: the rings' indices (ring * getStride() + stem), and how far
    // from the lower to the higher one; and the lower one's number among its stem's
    struct RingSpan
    {
        Int8 low;
        Int8 high;
        Float8 within;
        Float8 lowNumber;

        // along: from each stem's own base (0) to its tip (1)
        RingSpan(const TreeStems& stems, const Int8& stem, const Float8& along) noexcept;
    };
}
