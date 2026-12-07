#pragma once

#include "shading/Lobe.h"
#include "shading/VisibleNormalSampler.h"

namespace shading
{
    using namespace vectorization;

    // The GGX microfacet lobe's reflection without its Fresnel reflectance, D G / (4 NoV NoL), around the unit normal
    // N on the viewer's side for the unit view direction V and the roughness alpha: sampled by the distribution of
    // visible normals (Heitz 2018), the view direction mirrored at each microfacet normal. A sample's weight is
    // G2 / G1(V) (height-correlated), its density pdfGGX. A light's size widens it (value(): alpha plus half the
    // spread, at most 1; spreadNormalization() the square of alpha per the widened one, Karis 2013).
    class GGXReflectionLobe final : public Lobe
    {
    public:
        GGXReflectionLobe(const Float4& N, const Float4& V, Float alpha) noexcept;

        [[nodiscard]] Float8 evaluate(const Float3x8& directions) const noexcept override;

        [[nodiscard]] Float8 density(const Float3x8& directions) const noexcept override;

        [[nodiscard]] Float8 value(const Float3x8& directions, Float spread) const noexcept override;

        [[nodiscard]] Float spreadNormalization(Float spread) const noexcept override;

        [[nodiscard]] Float8 fresnelCosines(const Float3x8& directions) const noexcept override;

        // Directions below the surface come with their cosines as they are: the caller drops them
        LobeSamples sample(const Float8& xiX, const Float8& xiY) const noexcept override;

        // The cosine of the view direction to the normal, and Smith's masking of the view direction (0 for a view
        // from below)
        [[nodiscard]] Float viewCosine() const noexcept;
        [[nodiscard]] Float viewMasking() const noexcept;

    private:
        VisibleNormalSampler sampler;
        Float4 N;
        Float4 V;
        Float alpha;
        Float NoV;
        Float masking;

        // alpha widened by a light's size
        [[nodiscard]] Float widened(Float spread) const noexcept;

        // the cosines of the normal to the half vectors of V and the directions
        [[nodiscard]] Float8 halfVectorCosines(const Float3x8& directions) const noexcept;
    };
}
