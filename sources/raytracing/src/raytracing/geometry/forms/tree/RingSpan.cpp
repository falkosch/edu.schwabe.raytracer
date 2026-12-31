#include "raytracing/geometry/forms/tree/RingSpan.h"
#include "../../../../stdafx.h"

namespace raytracer
{
    RingSpan::RingSpan(const TreeStems& stems, const Int8& stem, const Float8& along) noexcept
    {
        // the rings' places are a power of their numbers
        const auto segments = static_cast<Float>(stems.getSegments());
        const auto even = stems.getSpacing() == One<Float>()
                              ? along
                              : pow(along, Float8(One<Float>() / stems.getSpacing()));
        lowNumber = clamp(floor(even * Float8(segments)), Zero<Float8>(), Float8(segments - One<Float>()));
        const auto before = convert<Int8>(lowNumber);
        const auto after = convert<Int8>(lowNumber + One<Float8>());
        const auto shareBefore = gather(stems.getShares().data(), before);
        const auto shareAfter = gather(stems.getShares().data(), after);
        within = clamp((along - shareBefore) / (shareAfter - shareBefore), Zero<Float8>(), One<Float8>());

        const auto stride = Int8(static_cast<Int>(stems.getStride()));
        low = before * stride + stem;
        high = after * stride + stem;
    }
}
