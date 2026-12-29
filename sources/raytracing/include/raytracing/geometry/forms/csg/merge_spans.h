#pragma once

#include "../SpanList.h"
#include "CSGOperation.h"

namespace raytracer
{
    // The spans of two solids combined, from theirs (Roth 1982): along the line, where the combination's inside begins
    // or ends, the bound of the operand whose crossing does it (the first one's where both cross there). Their bounds
    // come over as they are: a subtracted operand's entries become exits, its exits entries. Only spans that end ahead
    // of the ray's start (beyond 0); known as far as both are. Crossings within sameCrossing of each other count as
    // one: operands whose surfaces coincide (a hole's end in the face it is cut from, two boxes side by side) cross
    // there apart by their rounding, and what lay between them would show as specks of a surface. Of two that count
    // as one, a surface that is there stands for one that is cut out.
    void mergeSpans(CSGOperation operation, const SpanList& first, const SpanList& second, SpanList& spansOut) noexcept;

    // How far beyond a crossing at the distance another operand's counts as the same one: 64 eps of the distance and
    // of the operands' size (about 1 in their node's space)
    [[nodiscard]] Float sameCrossing(Float distance) noexcept;

    // Where a ray goes on whose full list of spans ends at the crossing at the distance (above 0): so far before it
    // that the crossing, which the new ray finds again, lies ahead of its start whatever the rounding (at the start it
    // might be behind it: a surface missed)
    [[nodiscard]] Float beforeCrossing(Float distance) noexcept;
}
