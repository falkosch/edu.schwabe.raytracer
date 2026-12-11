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

        // The same with a ratio of the indices per sample in place of the lobe's (a dispersive interface: each sample
        // refracted by the index of the wavelength that samples it); the densities of these ratios
        [[nodiscard]] LobeSamples sample(const Float8& xiX, const Float8& xiY, const Float8& etas) const noexcept;

        // The densities of one direction for 8 ratios of the indices, each as sample gives it for that ratio (a
        // dispersive interface's wavelengths: each refracts into the direction through a microfacet of its own, or
        // not at all: 0), and the cosines between V and these microfacets, which their Fresnel reflectances take
        [[nodiscard]] Float8 densities(
            const Float4& direction, const Float8& etas, Float8& fresnelCosines
        ) const noexcept;

    private:
        VisibleNormalSampler sampler;
        Float4 N;
        Float4 V;
        Float alpha;
        Float eta;
        Float NoV;
        Float masking;

        // the microfacet normals that refract V into the directions by the ratios, on the normal's side
        [[nodiscard]] Float3x8 refractingNormals(const Float3x8& directions, const Float8& etas) const noexcept;

        // D G1(V) |V . m| |L . m| / (NoV (eta V . m + L . m)^2) for the microfacet normals that refract V into the
        // directions by the ratios, the directions' cosines to the normal on the far side and V . m; 0 where no
        // microfacet does
        [[nodiscard]] Float8 visibleNormalDensity(
            const Float3x8& directions, const Float8& etas, Float8& NoT, Float8& VoM
        ) const noexcept;
    };
}
