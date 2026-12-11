#include "shading/conductor_reflectance.h"

namespace shading
{
    using vectorization::max;
    using vectorization::sqrt;

    Float8 conductorReflectance(const Float8& cosine, const Float8& n, const Float8& k) noexcept
    {
        // a^2 + b^2 = |eta^2 - sin^2|, a its real part's root: Rs = (a^2 + b^2 - 2 a cos + cos^2) / (... + ...),
        // Rp = Rs (cos^2 (a^2 + b^2) - 2 a cos sin^2 + sin^4) / (... + ...)
        const auto cos2 = sqr(cosine);
        const auto sin2 = One<Float8>() - cos2;
        const auto n2 = sqr(n);
        const auto k2 = sqr(k);
        const auto t0 = n2 - k2 - sin2;
        const auto a2b2 = sqrt(sqr(t0) + Float8(static_cast<Float>(4)) * n2 * k2);
        const auto a = sqrt(max(Half<Float8>() * (a2b2 + t0), Zero<Float8>()));
        const auto t1 = a2b2 + cos2;
        const auto t2 = Two<Float8>() * cosine * a;
        const auto rs = (t1 - t2) / (t1 + t2);
        const auto t3 = cos2 * a2b2 + sqr(sin2);
        const auto t4 = t2 * sin2;
        const auto rp = rs * (t3 - t4) / (t3 + t4);
        return Half<Float8>() * (rs + rp);
    }
}
