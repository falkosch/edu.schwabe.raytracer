#pragma once

#include "../ObjectShader.h"
#include "../water/WaterFoam.h"

#include <memory>

namespace raytracer
{
    using namespace vectorization;

    // A channel of water with the foam of its waves on it (WaterFoam): where that covers it, the channel has the foam's
    // value. For the diffusion, which foam has as white, and the specular reflectance and the transmittance, which it
    // hides. On what faces up: a pool's walls have none
    class FoamShader final : public Shader<ObjectShader, FacetIntersection, Float4>
    {
    public:
        // What dense foam throws back of the light: 0.55 where it is fresh (Whitlock et al. 1982, "Spectral reflectance
        // of whitecaps"; the less it covers, the less the sea has: Koepke 1984)
        static constexpr auto Reflectance = static_cast<Float>(0.55);

        FoamShader(
            std::unique_ptr<const ObjectShader::MaterialShader> water, std::shared_ptr<const WaterFoam> foam,
            const Float4& value
        ) noexcept;

        ~FoamShader() override;

        [[nodiscard]] Float4
        sample(const ObjectShader& object, const FacetIntersection& intersection) const noexcept override;

        // Whether the water's channel does
        [[nodiscard]] bool samplesImage() const noexcept override;

        [[nodiscard]] bool takesWidth() const noexcept override;

    private:
        std::unique_ptr<const ObjectShader::MaterialShader> water;
        std::shared_ptr<const WaterFoam> foam;
        Float4 value;
    };
}
