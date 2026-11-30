#include "raytracing/shading/brdf/ggx.h"

#include "raytracing/shading/brdf/VisibleNormalSampler.h"

namespace raytracer::brdf
{
    using vectorization::abs;
    using vectorization::max;
    using vectorization::sqrt;

    Float ggxD(const Float NoH, const Float alpha) noexcept
    {
        const auto a2 = sqr(alpha);
        const auto denominator = multiplyAdd(sqr(NoH), a2 - One<Float>(), One<Float>());
        return divide(a2, Pi<Float>() * sqr(denominator));
    }

    Float8 ggxD(const Float8& NoH, const Float alpha) noexcept
    {
        const auto a2 = sqr(alpha);
        const auto denominator = multiplyAdd(sqr(NoH), Float8(a2 - One<Float>()), One<Float8>());
        return Float8(a2) / (Pi<Float8>() * sqr(denominator));
    }

    Float ggxG_smith(const Float NoV, const Float NoL, const Float alpha) noexcept
    {
        const auto a2 = sqr(alpha);
        const auto oneMinusA2 = One<Float>() - a2;
        const auto ggxV = NoL * sqrt(multiplyAdd(sqr(NoV), oneMinusA2, a2));
        const auto ggxL = NoV * sqrt(multiplyAdd(sqr(NoL), oneMinusA2, a2));
        const auto denominator = ggxV + ggxL;
        if (denominator < Epsilon<Float>())
            return Zero<Float>();
        return divide(Two<Float>() * NoV * NoL, denominator);
    }

    Float8 ggxG_smith(const Float NoV, const Float8& NoL, const Float alpha) noexcept
    {
        const auto a2 = sqr(alpha);
        const auto oneMinusA2 = One<Float>() - a2;
        const auto ggxV = NoL * Float8(sqrt(multiplyAdd(sqr(NoV), oneMinusA2, a2)));
        const auto ggxL = Float8(NoV) * sqrt(multiplyAdd(sqr(NoL), Float8(oneMinusA2), Float8(a2)));
        const auto denominator = ggxV + ggxL;
        return select(
            denominator < Epsilon<Float8>(), Zero<Float8>(), Float8(Two<Float>() * NoV) * NoL / denominator
        );
    }

    Float ggxV_smith(const Float NoV, const Float NoL, const Float alpha) noexcept
    {
        const auto a2 = sqr(alpha);
        const auto oneMinusA2 = One<Float>() - a2;
        const auto ggxV = NoL * sqrt(multiplyAdd(sqr(NoV), oneMinusA2, a2));
        const auto ggxL = NoV * sqrt(multiplyAdd(sqr(NoL), oneMinusA2, a2));
        return divide(Half<Float>(), ggxV + ggxL);
    }

    Float8 ggxV_smith(const Float NoV, const Float8& NoL, const Float alpha) noexcept
    {
        const auto a2 = sqr(alpha);
        const auto oneMinusA2 = One<Float>() - a2;
        const auto ggxV = NoL * Float8(sqrt(multiplyAdd(sqr(NoV), oneMinusA2, a2)));
        const auto ggxL = Float8(NoV) * sqrt(multiplyAdd(sqr(NoL), Float8(oneMinusA2), Float8(a2)));
        return Half<Float8>() / (ggxV + ggxL);
    }

    static Float4 schlickFresnel(const Float4& F0, const Float4& cosTheta) noexcept
    {
        const auto oneMinusCos = One<Float4>() - cosTheta;
        const auto pow5 = sqr(sqr(oneMinusCos)) * oneMinusCos;
        return multiplyAdd(One<Float4>() - F0, pow5, F0);
    }

    Float4 evaluateGGX(
        const Float4& N, const Float4& V, const Float4& L,
        const Float4& F0, const Float alpha
    ) noexcept
    {
        const auto NoV = max(dot3(N, V), Zero<Float>());
        const auto NoL = max(dot3(N, L), Zero<Float>());
        if (NoV < Epsilon<Float>() || NoL < Epsilon<Float>())
            return Zero<Float4>();

        const auto H = normalize3(V + L);
        const auto NoH = max(dot3(N, H), Zero<Float>());
        const auto F = schlickFresnel(F0, max(dot3v(V, H), Zero<Float4>()));

        return F * (ggxD(NoH, alpha) * ggxV_smith(NoV, NoL, alpha));
    }

    Float evaluateGGX_DG(const Float NoV, const Float NoL, const Float NoH, const Float alpha) noexcept
    {
        if (NoV < Epsilon<Float>() || NoL < Epsilon<Float>())
            return Zero<Float>();

        return ggxD(NoH, alpha) * ggxV_smith(NoV, NoL, alpha);
    }

    Float8 evaluateGGX_DG(const Float NoV, const Float8& NoL, const Float8& NoH, const Float alpha) noexcept
    {
        if (NoV < Epsilon<Float>())
        {
            return Zero<Float8>();
        }
        return select(NoL < Epsilon<Float8>(), Zero<Float8>(), ggxD(NoH, alpha) * ggxV_smith(NoV, NoL, alpha));
    }

    spectral::SpectralVector schlickFresnelSpectral(const spectral::SpectralVector& F0,
                                                    const spectral::SpectralVector& cosTheta) noexcept
    {
        const auto oneMinusCos = One<spectral::SpectralVector>() - cosTheta;
        const auto pow5 = sqr(sqr(oneMinusCos)) * oneMinusCos;
        return multiplyAdd(One<spectral::SpectralVector>() - F0, pow5, F0);
    }

    Float4 sampleGGX(const Float4& N, const Float4& V, const Float4& xi, const Float alpha) noexcept
    {
        return reflect(V * -One<Float>(), sampleGGXNormal(N, V, xi, alpha));
    }

    Float4 sampleGGXNormal(const Float4& N, const Float4& V, const Float4& xi, const Float alpha) noexcept
    {
        return VisibleNormalSampler(N, V, alpha).sample(xi);
    }

    Float smithG1(const Float cosine, const Float alpha) noexcept
    {
        const auto a2 = sqr(alpha);
        const auto root = sqrt(multiplyAdd(One<Float>() - a2, sqr(cosine), a2));
        return Two<Float>() * cosine / (cosine + root);
    }

    Float8 smithG1(const Float8& cosine, const Float alpha) noexcept
    {
        const auto a2 = Float8(sqr(alpha));
        const auto root = sqrt(multiplyAdd(One<Float8>() - a2, sqr(cosine), a2));
        return (cosine + cosine) / (cosine + root);
    }

    Float pdfGGX(const Float NoV, const Float NoH, const Float alpha) noexcept
    {
        return smithG1(NoV, alpha) * ggxD(NoH, alpha) / (Two<Float>() * Two<Float>() * NoV);
    }

    Float8 pdfGGX(const Float NoV, const Float8& NoH, const Float alpha) noexcept
    {
        return ggxD(NoH, alpha) * Float8(smithG1(NoV, alpha) / (Two<Float>() * Two<Float>() * NoV));
    }
}
