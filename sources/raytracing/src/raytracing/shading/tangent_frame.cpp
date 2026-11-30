#include "raytracing/shading/tangent_frame.h"
#include "../../stdafx.h"

namespace raytracer
{
    MFloat4x4 tangentFrame(const Float4& normal) noexcept
    {
        // with s = sign(z) and a = -1 / (s + z):
        //   (1 + s x^2 a, s x y a, -s x)
        //   (x y a, s + y^2 a, -y)
        const auto sign = select(zzzz(normal) < Zero<Float4>(), NegativeOne<Float4>(), One<Float4>());
        const auto a = NegativeOne<Float4>() / (sign + zzzz(normal));
        // (x^2 a, x y a, -x, 0) and (x y a, y^2 a, -y, 0)
        const auto alongX = blend<false, false, true, true>(normal * (xxxx(normal) * a), zeroW(-xxxx(normal)));
        const auto alongY = blend<false, false, true, true>(normal * (yyyy(normal) * a), zeroW(-yyyy(normal)));
        return MFloat4x4(
            multiplyAdd(sign, alongX, OneX<Float4>()), multiplyAdd(sign, OneY<Float4>(), alongY), zeroW(normal),
            Zero<Float4>()
        );
    }
}
