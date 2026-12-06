#pragma once

#include "SpanBound.h"

namespace raytracer
{
    // A part of a ray's line inside a solid: from where it enters (a front face) to where it leaves (a back face)
    struct Span
    {
        SpanBound entry;
        SpanBound exit;
    };
}
