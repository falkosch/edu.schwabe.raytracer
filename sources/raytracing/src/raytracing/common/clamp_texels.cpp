#include "raytracing/common/clamp_texels.h"
#include "../../stdafx.h"

namespace raytracer
{
    void clampTexels(HDRImage& image) noexcept
    {
        const auto resolution = image.getResolution();
        const auto count = x(resolution) * y(resolution);
        auto* const texels = image.getData();
        // the largest finite channel: NaN and the infinities compare false
        auto largest = Zero<Float4>();
        for (auto index = Zero<ASizeT>(); index < count; ++index)
        {
            const auto& texel = texels[index];
            largest = select((texel > largest) & (texel < Infinity<Float4>()), texel, largest);
        }
        const auto finiteLargest = maxv(largest);
        for (auto index = Zero<ASizeT>(); index < count; ++index)
        {
            auto& texel = texels[index];
            // positive values stay (NaN isn't), the positive infinity takes the largest
            texel = select(
                texel == Infinity<Float4>(), finiteLargest, select(texel > Zero<Float4>(), texel, Zero<Float4>())
            );
        }
    }
}
