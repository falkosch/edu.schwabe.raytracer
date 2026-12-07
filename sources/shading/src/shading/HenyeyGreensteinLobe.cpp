#include "shading/HenyeyGreensteinLobe.h"

#include "shading/tangent_frame.h"

namespace shading
{
    namespace
    {
        // below this anisotropy the phase function is taken as even: its inverse divides by g
        constexpr auto IsotropicBelow = static_cast<Float>(1e-3);
    }

    HenyeyGreensteinLobe::HenyeyGreensteinLobe(const Float4& direction, const Float g) noexcept
        : direction(direction), g(g)
    {
    }

    Float8 HenyeyGreensteinLobe::phase(const Float8& cosines) const noexcept
    {
        const auto fourPi = Two<Float>() * Two<Float>() * Pi<Float>();
        const auto g2 = g * g;
        // 1 + g^2 - 2 g cos, at least (1 - |g|)^2: 0 in the one direction of |g| = 1, where all the light goes on
        // (or back) and the function has no value (0 here)
        const auto base = negativeMultiplyAdd(Float8(g + g), cosines, Float8(One<Float>() + g2));
        const auto spread = base > Zero<Float8>();
        return select(
            spread,
            Float8((One<Float>() - g2) / fourPi) / select(spread, base * sqrt(base), One<Float8>()), Zero<Float8>()
        );
    }

    Float8 HenyeyGreensteinLobe::evaluate(const Float3x8& directions) const noexcept
    {
        return phase(dot(directions, convert<Float3>(direction)));
    }

    Float8 HenyeyGreensteinLobe::density(const Float3x8& directions) const noexcept
    {
        return evaluate(directions);
    }

    Float8 HenyeyGreensteinLobe::value(const Float3x8& directions, const Float) const noexcept
    {
        return evaluate(directions);
    }

    Float HenyeyGreensteinLobe::spreadNormalization(const Float) const noexcept
    {
        return One<Float>();
    }

    Float8 HenyeyGreensteinLobe::fresnelCosines(const Float3x8& directions) const noexcept
    {
        return dot(directions, convert<Float3>(direction));
    }

    LobeSamples HenyeyGreensteinLobe::sample(const Float8& xiX, const Float8& xiY) const noexcept
    {
        // the cosine by the inverse of its distribution: (1 + g^2 - ((1 - g^2) / (1 - g + 2 g xi))^2) / (2 g), or
        // even in [-1, 1] without anisotropy
        auto cosines = negativeMultiplyAdd(Two<Float8>(), xiX, One<Float8>());
        if (vectorization::abs(g) > IsotropicBelow)
        {
            const auto g2 = g * g;
            // (the divisor is 0 only with |g| = 1, whose ratio is 0: the one direction)
            const auto divisor = multiplyAdd(Float8(g + g), xiX, Float8(One<Float>() - g));
            const auto finite = divisor > Zero<Float8>();
            const auto ratio =
                select(finite, Float8(One<Float>() - g2) / select(finite, divisor, One<Float8>()), Zero<Float8>());
            cosines = clamp(
                (Float8(One<Float>() + g2) - sqr(ratio)) / Float8(g + g), NegativeOne<Float8>(), One<Float8>()
            );
        }
        const auto sines = sqrt(max(negativeMultiplyAdd(cosines, cosines, One<Float8>()), Zero<Float8>()));
        Float8 sinPhi, cosPhi;
        sincos(xiY * (Two<Float8>() * Pi<Float8>()), sinPhi, cosPhi);
        // in the frame around the direction
        const auto directions = Float3x8(sines * cosPhi, sines * sinPhi, cosines) * tangentFrame(direction);
        return {directions, One<Float8>(), phase(cosines), cosines};
    }

    Float4 HenyeyGreensteinLobe::sample(const Float4& xi) const noexcept
    {
        const auto xiX = xxxx(xi);
        auto cosine = negativeMultiplyAdd(Two<Float4>(), xiX, One<Float4>());
        if (vectorization::abs(g) > IsotropicBelow)
        {
            const auto g2 = g * g;
            const auto divisor = multiplyAdd(Float4(g + g), xiX, Float4(One<Float>() - g));
            const auto finite = divisor > Zero<Float4>();
            const auto ratio =
                select(finite, Float4(One<Float>() - g2) / select(finite, divisor, One<Float4>()), Zero<Float4>());
            cosine = clamp(
                (Float4(One<Float>() + g2) - sqr(ratio)) / Float4(g + g), NegativeOne<Float4>(), One<Float4>()
            );
        }
        const auto sine = sqrt(max(negativeMultiplyAdd(cosine, cosine, One<Float4>()), Zero<Float4>()));
        Float4 sinPhi, cosPhi;
        sincos(yyyy(xi) * (Two<Float4>() * Pi<Float4>()), sinPhi, cosPhi);
        // (sin cos(phi), sin sin(phi), cos, 0) in the frame around the direction
        const auto around = sine * blend<false, true, false, false>(cosPhi, sinPhi);
        return blend<false, false, true, true>(around, zeroW(cosine)) * tangentFrame(direction);
    }
}
