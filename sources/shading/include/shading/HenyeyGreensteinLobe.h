#pragma once

#include "shading/Lobe.h"

namespace shading
{
    using namespace vectorization;

    // Henyey and Greenstein's phase function of a scattering medium, around the unit direction the light travels in:
    // (1 - g^2) / (4 pi (1 + g^2 - 2 g cos)^(3/2)) for the cosine between that and the direction it goes on in. The
    // anisotropy g, in (-1, 1), is its mean cosine: 0 scatters evenly, above it forwards. Its directions are the ones
    // the light goes on in; it is sampled exactly (the weights are 1).
    class HenyeyGreensteinLobe final : public Lobe
    {
    public:
        HenyeyGreensteinLobe(const Float4& direction, Float g) noexcept;

        [[nodiscard]] Float8 evaluate(const Float3x8& directions) const noexcept override;

        [[nodiscard]] Float8 density(const Float3x8& directions) const noexcept override;

        [[nodiscard]] Float8 value(const Float3x8& directions, Float spread) const noexcept override;

        [[nodiscard]] Float spreadNormalization(Float spread) const noexcept override;

        [[nodiscard]] Float8 fresnelCosines(const Float3x8& directions) const noexcept override;

        LobeSamples sample(const Float8& xiX, const Float8& xiY) const noexcept override;

        // One direction for a point of the unit square (in xy): what a random walk takes at each of its scatterings,
        // whose directions follow from one another
        Float4 sample(const Float4& xi) const noexcept;

    private:
        Float4 direction;
        Float g;

        [[nodiscard]] Float8 phase(const Float8& cosines) const noexcept;
    };
}
