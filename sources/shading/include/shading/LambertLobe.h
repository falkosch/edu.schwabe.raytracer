#pragma once

#include "shading/Lobe.h"

namespace shading
{
    using namespace vectorization;

    // Lambert's lobe around a unit normal: the value 1 / pi over its hemisphere, sampled by the cosine (sampleLambert).
    // Around the normal on the viewer's side it is the diffuse reflection, around the opposite one the diffuse
    // transmission of a thin translucent surface.
    class LambertLobe final : public Lobe
    {
    public:
        explicit LambertLobe(const Float4& N) noexcept;

        [[nodiscard]] Float8 evaluate(const Float3x8& directions) const noexcept override;

        [[nodiscard]] Float8 density(const Float3x8& directions) const noexcept override;

        [[nodiscard]] Float8 value(const Float3x8& directions, Float spread) const noexcept override;

        [[nodiscard]] Float spreadNormalization(Float spread) const noexcept override;

        [[nodiscard]] Float8 fresnelCosines(const Float3x8& directions) const noexcept override;

        LobeSamples sample(const Float8& xiX, const Float8& xiY) const noexcept override;

    private:
        Float4 N;
    };
}
