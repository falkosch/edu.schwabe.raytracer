#include "raytracing/geometry/forms/SpanList.h"
#include "../../../stdafx.h"

namespace raytracer
{
    SpanList::SpanList() noexcept : count(Zero<ASizeT>()), knownUntil(Infinity<Float>())
    {
    }

    bool SpanList::empty() const noexcept
    {
        return count == Zero<ASizeT>();
    }

    const Span* SpanList::begin() const noexcept
    {
        return spans;
    }

    const Span* SpanList::end() const noexcept
    {
        return spans + count;
    }

    Span* SpanList::begin() noexcept
    {
        return spans;
    }

    Span* SpanList::end() noexcept
    {
        return spans + count;
    }

    void SpanList::add(const SpanBound& entry, const SpanBound& exit) noexcept
    {
        if (count == Capacity)
        {
            knownUntil = min(knownUntil, entry.distance);
            return;
        }
        spans[count++] = Span{entry, exit};
    }

    void
    SpanList::add(const Float entry, const UInt_32 entrySurface, const Float exit, const UInt_32 exitSurface) noexcept
    {
        add(SpanBound{entry, entrySurface, Zero<UInt_32>(), false, false},
            SpanBound{exit, exitSurface, Zero<UInt_32>(), false, false});
    }
}
