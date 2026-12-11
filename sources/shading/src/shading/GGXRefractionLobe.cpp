#include "shading/GGXRefractionLobe.h"

#include "shading/ggx.h"

namespace shading
{
    GGXRefractionLobe::GGXRefractionLobe(
        const Float4& N, const Float4& V, const Float alpha, const Float eta
    ) noexcept
        : sampler(N, V, alpha), N(N), V(V), alpha(alpha), eta(eta), NoV(dot3(N, V)),
          masking(NoV > Zero<Float>() ? smithG1(NoV, alpha) : Zero<Float>())
    {
    }

    Float3x8 GGXRefractionLobe::refractingNormals(const Float3x8& directions, const Float8& etas) const noexcept
    {
        // along -(eta V + L)
        const auto along = Float3x8(convert<Float3>(V)) * etas + directions;
        const auto reciprocalLength = rlength(along);
        const auto side = select(
            dot(along, convert<Float3>(N)) < Zero<Float8>(), NegativeOne<Float8>(), One<Float8>()
        );
        return along * (reciprocalLength * side);
    }

    Float8 GGXRefractionLobe::visibleNormalDensity(
        const Float3x8& directions, const Float8& etas, Float8& NoT, Float8& VoM
    ) const noexcept
    {
        const auto view = Float3x8(convert<Float3>(V));
        NoT = -dot(directions, convert<Float3>(N));
        const auto microfacetNormals = refractingNormals(directions, etas);
        VoM = dot(microfacetNormals, view);
        const auto LoM = dot(microfacetNormals, directions);
        const auto NoM = dot(microfacetNormals, convert<Float3>(N));
        const auto denominator = multiplyAdd(etas, VoM, LoM);
        const auto density = ggxD(max(NoM, Zero<Float8>()), alpha) * Float8(masking) * VoM * abs(LoM)
            / (Float8(NoV) * sqr(denominator));
        // refracted: V and the direction on opposite sides of the microfacet, the direction below the surface
        const auto refracts = (VoM > Zero<Float8>()) & (LoM < Zero<Float8>()) & (NoT > Zero<Float8>())
            & (abs(denominator) > Zero<Float8>());
        return select(refracts, density, Zero<Float8>());
    }

    Float8 GGXRefractionLobe::evaluate(const Float3x8& directions) const noexcept
    {
        if (!(masking > Zero<Float>()))
        {
            return Zero<Float8>();
        }
        Float8 NoT;
        Float8 VoM;
        const auto density = visibleNormalDensity(directions, Float8(eta), NoT, VoM);
        // the value times the cosine is the density times G2 / G1(V)
        const auto weight = ggxG_smith(NoV, max(NoT, Zero<Float8>()), alpha) / Float8(masking);
        return select(density > Zero<Float8>(), density * weight, Zero<Float8>());
    }

    Float8 GGXRefractionLobe::density(const Float3x8& directions) const noexcept
    {
        if (!(masking > Zero<Float>()))
        {
            return Zero<Float8>();
        }
        Float8 NoT;
        Float8 VoM;
        return visibleNormalDensity(directions, Float8(eta), NoT, VoM);
    }

    Float8 GGXRefractionLobe::value(const Float3x8& directions, const Float) const noexcept
    {
        const auto NoT = -dot(directions, convert<Float3>(N));
        const auto below = NoT > Zero<Float8>();
        return select(below, evaluate(directions) / select(below, NoT, One<Float8>()), Zero<Float8>());
    }

    Float GGXRefractionLobe::spreadNormalization(const Float) const noexcept
    {
        return One<Float>();
    }

    Float8 GGXRefractionLobe::fresnelCosines(const Float3x8& directions) const noexcept
    {
        return dot(refractingNormals(directions, Float8(eta)), convert<Float3>(V));
    }

    Float8 GGXRefractionLobe::densities(
        const Float4& direction, const Float8& etas, Float8& fresnelCosines
    ) const noexcept
    {
        Float8 NoT;
        const auto density = visibleNormalDensity(Float3x8(convert<Float3>(direction)), etas, NoT, fresnelCosines);
        return masking > Zero<Float>() ? density : Zero<Float8>();
    }

    LobeSamples GGXRefractionLobe::sample(const Float8& xiX, const Float8& xiY) const noexcept
    {
        return sample(xiX, xiY, Float8(eta));
    }

    LobeSamples GGXRefractionLobe::sample(const Float8& xiX, const Float8& xiY, const Float8& etas) const noexcept
    {
        const auto incident = -V;
        const auto microfacetNormals = NoV > Zero<Float>() ? sampler.sample(xiX, xiY) : Float3x8(convert<Float3>(N));
        const auto NoI = dot(microfacetNormals, convert<Float3>(incident));
        const auto directions =
            refractEta(Float3x8(convert<Float3>(incident)), microfacetNormals, NoI, etas);
        // a microfacet that reflects totally refracts into the zero vector: its cosine isn't positive
        const auto NoT = -dot(directions, convert<Float3>(N));
        Float8 unused;
        Float8 unusedVoM;
        return {
            directions,
            masking > Zero<Float>() ? ggxG_smith(NoV, NoT, alpha) / Float8(masking) : smithG1(NoT, alpha),
            masking > Zero<Float>() ? visibleNormalDensity(directions, etas, unused, unusedVoM) : Zero<Float8>(), -NoI
        };
    }
}
