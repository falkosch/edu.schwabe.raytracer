#pragma once

#include "EnvironmentLight.h"

#include <memory>

namespace raytracer
{
    using namespace vectorization;

    // A background of one colour that lights the scene as a light too (EnvironmentLight), as an image or a sky does:
    // the hits send shadow rays to it, weighed against the diffuse and glossy rays, portals take their share of them,
    // and the fog scatters its light. It shows what the colour's own shader shows (RGBBackgroundShader,
    // ColorSpectrumBackgroundShader), which without this class lights by the diffuse and glossy rays alone. All
    // directions are alike: all such backgrounds share one sampler, so a new colour builds no grid. It serves stars
    // without air too (SpaceShader), whose glow is even enough
    class ColorEnvironmentShader final : public EnvironmentLight
    {
        std::unique_ptr<const SceneShader::BackgroundShader> shown;
        Float4 radiance;

    public:
        // shown: the colour's shader, the same radiance in every direction (or about the same: the stars'); rgb: that
        // radiance's linear sRGB, on average
        ColorEnvironmentShader(std::unique_ptr<const SceneShader::BackgroundShader> shown, const Float4& rgb);

        ~ColorEnvironmentShader() override;

        spectral::Spectrum sample(const SceneShader& sceneShader, const BackgroundQuery& query) const noexcept override;

        [[nodiscard]] bool samplesImage() const noexcept override;

        [[nodiscard]] bool showsPoints() const noexcept override;

        [[nodiscard]] Float passesDiscs(const BackgroundQuery& query, Float distance) const noexcept override;

        [[nodiscard]] Float4 meanRGB() const noexcept override;
    };
}
