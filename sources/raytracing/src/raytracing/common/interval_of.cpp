#include "raytracing/common/interval_of.h"
#include "../../stdafx.h"

namespace raytracer
{
    Float8 intervalOf(
        const Float* const starts, const Float8& offsets, const Float8& counts, const ASizeT maxCount,
        const Float8& values
    ) noexcept
    {
        auto low = Zero<Float8>();
        auto high = counts;
        for (auto step = maxCount; step > One<ASizeT>(); step = (step + One<ASizeT>()) / Two<ASizeT>())
        {
            const auto middle = floor((low + high) * Half<Float8>());
            const auto above = values >= gather(starts, convert<Int8>(offsets + middle));
            low = select(above, middle, low);
            high = select(above, high, middle);
        }
        return low;
    }
}
