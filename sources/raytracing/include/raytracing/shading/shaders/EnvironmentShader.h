#pragma once

#include "EnvironmentProjection.h"

#include "../../common/HDRImage.h"
#include "../EnvironmentSampler.h"
#include "../SceneShader.h"

namespace raytracer
{
    using namespace vectorization;

    // Background from an environment image in the given projection. It lights the scene as a light too: its sampler
    // picks directions by the image's brightness (SceneShader::sampleEnvironmentLight).
    class EnvironmentShader final : public Shader<SceneShader, BackgroundQuery, spectral::Spectrum>
    {
        Size2 resolution;
        Float4 alignedSize;
        const HDRImage* environmentImage;
        EnvironmentProjection projection;
        Float horizonRadius;
        TextureWrap wrap;
        EnvironmentSampler directions;

    public:
        // horizonRadius: where the horizon lies in the image (AllSkyFisheye only), half its width by default
        explicit EnvironmentShader(
            const HDRImage& image, EnvironmentProjection projection = EnvironmentProjection::FisheyeDome,
            Float horizonRadius = Half<Float>()
        );

        ~EnvironmentShader() override;

        spectral::Spectrum sample(const SceneShader& sceneShader, const BackgroundQuery& query) const noexcept override;

        // The image's linear sRGB towards a unit direction
        [[nodiscard]] Float4 rgb(const Float4& direction) const noexcept;

        // Directions towards the image by its brightness
        [[nodiscard]] const EnvironmentSampler& sampler() const noexcept;
    };
}
