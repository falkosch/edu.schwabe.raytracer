#pragma once

#include "shading/Lobe.h"
#include "shading/VisibleNormalSampler.h"

namespace shading
{
    using namespace vectorization;

    // The GGX microfacet lobe's refraction (Walter et al. 2007) without what its Fresnel reflectance leaves, around
    // the unit normal N on the viewer's side for the unit view direction V, the roughness alpha and the ratio eta of
    // the refraction indices (the viewer's side per the other one): the view direction refracted at microfacet normals
    // of the distribution of visible normals (Heitz 2018). Its directions lead away from the surface on the other
    // side. A sample's weight is G2 / G1(V), as the reflection's. The radiance's change with the indices isn't in it.
    // A light's size doesn't widen it.
    class GGXRefractionLobe final : public Lobe
    {
    public:
        GGXRefractionLobe(const Float4& N, const Float4& V, Float alpha, Float eta) noexcept;

        [[nodiscard]] Float8 evaluate(const Float3x8& directions) const noexcept override;

        [[nodiscard]] Float8 density(const Float3x8& directions) const noexcept override;

        [[nodiscard]] Float8 value(const Float3x8& directions, Float spread) const noexcept override;

        [[nodiscard]] Float spreadNormalization(Float spread) const noexcept override;

        [[nodiscard]] Float8 fresnelCosines(const Float3x8& directions) const noexcept override;

        // A microfacet that reflects totally gives the zero vector as its direction (and the weight and density 0);
        // directions that don't cross the surface come as they are: the caller drops both
        LobeSamples sample(const Float8& xiX, const Float8& xiY) const noexcept override;

    private:
        VisibleNormalSampler sampler;
        Float4 N;
        Float4 V;
        Float alpha;
        Float eta;
        Float NoV;
        Float masking;

        // the microfacet normals that refract V into the directions, on the normal's side
        [[nodiscard]] Float3x8 refractingNormals(const Float3x8& directions) const noexcept;

        // D G1(V) |V . m| |L . m| / (NoV (eta V . m + L . m)^2) for the microfacet normals that refract V into the
        // directions, and the directions' cosines to the normal on the far side; 0 where no microfacet does
        [[nodiscard]] Float8 visibleNormalDensity(const Float3x8& directions, Float8& NoT) const noexcept;
    };
}
