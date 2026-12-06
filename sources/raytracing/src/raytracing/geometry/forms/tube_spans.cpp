#include "raytracing/geometry/forms/tube_spans.h"
#include "../../../stdafx.h"

namespace raytracer
{
    namespace
    {
        constexpr ASizeT Lanes = 8;

        struct Crossing
        {
            Float distance;
            bool exit;
        };
    }

    void addTubeSpans(const RayCast& rayCast, const Float8& crossings, const Float start, SpanList& spansOut) noexcept
    {
        addTubeSpans(rayCast, crossings, Infinity<Float8>(), start, spansOut);
    }

    void addTubeSpans(
        const RayCast& rayCast, const Float8& crossings, const Float8& moreCrossings, const Float start,
        SpanList& spansOut
    ) noexcept
    {
        // the crossings there are in their order along the line, an entry before an exit at the same distance
        alignas(YMM_ALIGNMENT) Float distances[2 * Lanes];
        store(crossings, distances);
        store(moreCrossings, distances + Lanes);
        Crossing ordered[2 * Lanes];
        auto count = Zero<ASizeT>();
        for (auto lane = Zero<ASizeT>(); lane < 2 * Lanes; ++lane)
        {
            if (!(distances[lane] < Infinity<Float>()))
            {
                continue;
            }
            const Crossing crossing{distances[lane], (lane & 1) != 0};
            auto index = count++;
            for (; index > 0; --index)
            {
                const auto& before = ordered[index - 1];
                if (before.distance < crossing.distance
                    || (before.distance == crossing.distance && (!before.exit || crossing.exit)))
                {
                    break;
                }
                ordered[index] = before;
            }
            ordered[index] = crossing;
        }

        // from outside the solid on: a second entry or exit in a row is the same crossing again
        auto in = false;
        auto entry = Zero<Float>();
        for (auto index = Zero<ASizeT>(); index < count; ++index)
        {
            const auto& crossing = ordered[index];
            if (!crossing.exit)
            {
                if (!in)
                {
                    in = true;
                    entry = crossing.distance;
                }
                continue;
            }
            if (!in)
            {
                continue;
            }
            in = false;
            if (crossing.distance <= start || entry >= rayCast.maxDistance)
            {
                continue;
            }
            spansOut.add(
                entry <= start ? NegativeInfinity<Float>() : entry, Zero<UInt_32>(), crossing.distance, Zero<UInt_32>()
            );
        }
    }
}
