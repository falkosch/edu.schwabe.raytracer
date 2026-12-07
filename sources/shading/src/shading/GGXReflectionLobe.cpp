#include "shading/GGXReflectionLobe.h"

#include "shading/ggx.h"

namespace shading
{
    GGXReflectionLobe::GGXReflectionLobe(const Float4& N, const Float4& V, const Float alpha) noexcept
        : sampler(N, V, alpha), N(N), V(V), alpha(alpha), NoV(dot3(N, V)),
          masking(NoV > Zero<Float>() ? smithG1(NoV, alpha) : Zero<Float>())
    {
    }

    Float8 GGXReflectionLobe::halfVectorCosines(const Float3x8& directions) const noexcept
    {
        const auto halfVectors = normalize(directions + Float3x8(convert<Float3>(V)));
        return max(dot(halfVectors, convert<Float3>(N)), Zero<Float8>());
    }

    Float8 GGXReflectionLobe::evaluate(const Float3x8& directions) const noexcept
    {
        if (!(NoV > Zero<Float>()))
        {
            return Zero<Float8>();
        }
        const auto NoL = max(dot(directions, convert<Float3>(N)), Zero<Float8>());
        return evaluateGGX_DG(NoV, NoL, halfVectorCosines(directions), alpha) * NoL;
    }

    Float8 GGXReflectionLobe::density(const Float3x8& directions) const noexcept
    {
        if (!(NoV > Zero<Float>()))
        {
            return Zero<Float8>();
        }
        // a half vector below the surface is no microfacet normal
        const auto NoH = halfVectorCosines(directions);
        return select(NoH > Zero<Float8>(), pdfGGX(NoV, NoH, alpha), Zero<Float8>());
    }

    Float GGXReflectionLobe::widened(const Float spread) const noexcept
    {
        return spread > Zero<Float>() ? min(One<Float>(), alpha + Half<Float>() * spread) : alpha;
    }

    Float8 GGXReflectionLobe::value(const Float3x8& directions, const Float spread) const noexcept
    {
        const auto NoL = max(dot(directions, convert<Float3>(N)), Zero<Float8>());
        return evaluateGGX_DG(NoV, NoL, halfVectorCosines(directions), widened(spread));
    }

    Float GGXReflectionLobe::spreadNormalization(const Float spread) const noexcept
    {
        const auto wide = widened(spread);
        return wide > alpha ? sqr(alpha / wide) : One<Float>();
    }

    Float8 GGXReflectionLobe::fresnelCosines(const Float3x8& directions) const noexcept
    {
        const auto view = Float3x8(convert<Float3>(V));
        return dot(normalize(directions + view), convert<Float3>(V));
    }

    LobeSamples GGXReflectionLobe::sample(const Float8& xiX, const Float8& xiY) const noexcept
    {
        const auto microfacetNormals = sampler.sample(xiX, xiY);
        // V mirrored at the microfacets: 2 (V . m) m - V
        const auto VoM = dot(microfacetNormals, convert<Float3>(V));
        const auto directions = microfacetNormals * (VoM + VoM) - Float3x8(convert<Float3>(V));
        const auto NoL = dot(directions, convert<Float3>(N));
        const auto NoH = max(dot(microfacetNormals, convert<Float3>(N)), Zero<Float8>());
        return {
            directions,
            masking > Zero<Float>() ? ggxG_smith(NoV, NoL, alpha) / Float8(masking) : smithG1(NoL, alpha),
            pdfGGX(NoV, NoH, alpha), VoM
        };
    }

    Float GGXReflectionLobe::viewCosine() const noexcept
    {
        return NoV;
    }

    Float GGXReflectionLobe::viewMasking() const noexcept
    {
        return masking;
    }
}
