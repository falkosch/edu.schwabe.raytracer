#pragma once

#include "../SpanList.h"
#include "CSGOperation.h"

namespace raytracer
{
    // The spans of two solids combined, from theirs (Roth 1982): along the line, where the combination's inside begins
    // or ends, the bound of the operand whose crossing does it (the first one's where both cross there). Their bounds
    // come over as they are: a subtracted operand's entries become exits, its exits entries. Only spans that end ahead
    // of the ray's start (beyond 0); known as far as both are.
    void mergeSpans(CSGOperation operation, const SpanList& first, const SpanList& second, SpanList& spansOut) noexcept;
}
