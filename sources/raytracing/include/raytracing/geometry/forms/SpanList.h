#pragma once

#include "Span.h"

namespace raytracer
{
    using namespace vectorization;

    // The spans of a ray's line inside a solid, in their order along it and apart from each other: those of a CSG
    // node's operands and its own, on the stack. Its capacity is fixed: the spans beyond it are left out, and the list
    // is known only up to the first one of them (knownUntil); a CSG node then looks again from there on.
    struct SpanList
    {
        static constexpr ASizeT Capacity = 16;

        Span spans[Capacity];
        ASizeT count;

        // From here on, spans may be missing: positive infinity where all fitted
        Float knownUntil;

        SpanList() noexcept;

        [[nodiscard]] bool empty() const noexcept;

        [[nodiscard]] const Span* begin() const noexcept;
        [[nodiscard]] const Span* end() const noexcept;
        [[nodiscard]] Span* begin() noexcept;
        [[nodiscard]] Span* end() noexcept;

        // Adds a span beyond the last one; one that doesn't fit is left out, and the list is known up to its entry
        void add(const SpanBound& entry, const SpanBound& exit) noexcept;

        // Adds a span of the form's own surfaces, not yet an operand of a CSG node
        void add(Float entry, UInt_32 entrySurface, Float exit, UInt_32 exitSurface) noexcept;
    };
}
