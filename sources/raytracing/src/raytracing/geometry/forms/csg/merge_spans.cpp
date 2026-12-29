#include "raytracing/geometry/forms/csg/merge_spans.h"
#include "../../../../stdafx.h"

namespace raytracer
{
    namespace
    {
        [[nodiscard]] bool inside(const CSGOperation operation, const bool first, const bool second) noexcept
        {
            switch (operation)
            {
            case CSGOperation::Intersection:
                return first && second;
            case CSGOperation::Difference:
                return first && !second;
            case CSGOperation::Union:
                break;
            }
            return first || second;
        }

        // The bound where an operand next enters (outside its spans) or leaves (inside one), none after its last span
        [[nodiscard]] const SpanBound* nextBound(const SpanList& spans, const ASizeT index, const bool in) noexcept
        {
            if (index == spans.count)
            {
                return nullptr;
            }
            return in ? &spans.spans[index].exit : &spans.spans[index].entry;
        }
    }

    Float sameCrossing(const Float distance) noexcept
    {
        return static_cast<Float>(64) * Epsilon<Float>() * (std::abs(distance) + One<Float>());
    }

    Float beforeCrossing(const Float distance) noexcept
    {
        return max(distance - Two<Float>() * sameCrossing(distance), Half<Float>() * distance);
    }

    void mergeSpans(
        const CSGOperation operation, const SpanList& first, const SpanList& second, SpanList& spansOut
    ) noexcept
    {
        const auto known = min(first.knownUntil, second.knownUntil);
        auto firstIndex = Zero<ASizeT>();
        auto secondIndex = Zero<ASizeT>();
        auto inFirst = false;
        auto inSecond = false;
        SpanBound entry{};
        for (;;)
        {
            const auto* firstBound = nextBound(first, firstIndex, inFirst);
            const auto* secondBound = nextBound(second, secondIndex, inSecond);
            if (!firstBound && !secondBound)
            {
                break;
            }
            const auto distance = min(
                firstBound ? firstBound->distance : Infinity<Float>(),
                secondBound ? secondBound->distance : Infinity<Float>()
            );
            if (known < Infinity<Float>() && distance >= known)
            {
                break;
            }
            // (a span from minus infinity on has no distance to add to: the bound at the distance crosses anyway)
            const auto same = distance + sameCrossing(distance);
            const auto firstCrosses =
                firstBound && (firstBound->distance == distance || firstBound->distance <= same);
            const auto secondCrosses =
                secondBound && (secondBound->distance == distance || secondBound->distance <= same);
            const auto before = inside(operation, inFirst, inSecond);
            if (firstCrosses)
            {
                firstIndex += inFirst ? One<ASizeT>() : Zero<ASizeT>();
                inFirst = !inFirst;
            }
            if (secondCrosses)
            {
                secondIndex += inSecond ? One<ASizeT>() : Zero<ASizeT>();
                inSecond = !inSecond;
            }
            const auto after = inside(operation, inFirst, inSecond);
            if (before == after)
            {
                continue;
            }

            // the first operand's crossing where it goes the combination's way, else the second one's (a subtracted
            // operand's exit enters the difference); where the first one's surface is cut out, the second one's beside
            // it if that is there
            const auto secondWay = operation == CSGOperation::Difference ? !after : after;
            const auto firstMakes = firstCrosses && inFirst == after;
            const auto secondStands =
                secondCrosses && inSecond == secondWay && firstMakes && firstBound->cutOut && !secondBound->cutOut;
            const auto& bound = firstMakes && !secondStands ? *firstBound : *secondBound;
            if (after)
            {
                entry = bound;
            }
            else if (bound.distance > Zero<Float>())
            {
                spansOut.add(entry, bound);
            }
        }
        if (inside(operation, inFirst, inSecond))
        {
            // the inside goes on beyond what the operands know: the exit is unknown, at the end of what is known
            spansOut.add(entry, SpanBound{known, Zero<UInt_32>(), Zero<UInt_32>(), false, false});
        }
        spansOut.knownUntil = min(spansOut.knownUntil, known);
    }
}
