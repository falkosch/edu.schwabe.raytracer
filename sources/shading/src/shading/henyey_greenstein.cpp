#include "shading/henyey_greenstein.h"

namespace shading
{
    Float8 henyeyGreenstein(const Float8& cosines, const Float8& g) noexcept
    {
        const auto fourPi = Two<Float>() * Two<Float>() * Pi<Float>();
        const auto g2 = g * g;
        // 1 + g^2 - 2 g cos, at least (1 - |g|)^2: 0 in the one direction of |g| = 1, where all the light goes on
        // (or back) and the function has no value (0 here)
        const auto base = negativeMultiplyAdd(g + g, cosines, One<Float8>() + g2);
        const auto spread = base > Zero<Float8>();
        return select(
            spread,
            (One<Float8>() - g2) / Float8(fourPi) / select(spread, base * sqrt(base), One<Float8>()), Zero<Float8>()
        );
    }
}
