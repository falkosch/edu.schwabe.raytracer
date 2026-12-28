#pragma once

#include "EnvironmentLight.h"
#include "EnvironmentProjection.h"

#include "../../common/HDRImage.h"

namespace raytracer
{
    using namespace vectorization;

    // Background from an environment image in the given projection, turned by an orientation and brightened by a
    // factor. It lights the scene as a light too (EnvironmentLight): its sampler picks directions by the image's
    // brightness. The sampler stays in the image's frame and doesn't depend on the brightness, so a shader of the same
    // image turned or brightened anew shares it (no new grid).
    class EnvironmentShader final : public EnvironmentLight
    {
        Size2 resolution;
        Float4 alignedSize;
        const HDRImage* environmentImage;
        EnvironmentProjection projection;
        Float horizonRadius;
        TextureWrap wrap;

        // The image's linear sRGB towards a unit direction in its own frame, filtered over the angle spread
        [[nodiscard]] Float4 imageRGB(const Float4& imageDirection, Float spread = Zero<Float>()) const noexcept;

    public:
        // horizonRadius: where the horizon lies in the image (AllSkyFisheye only), half its width by default;
        // orientation: the image's axes in the world (a rotation, its columns the axes); brightness: the factor of the
        // image's radiance
        explicit EnvironmentShader(
            const HDRImage& image, EnvironmentProjection projection = EnvironmentProjection::FisheyeDome,
            Float horizonRadius = Half<Float>(), const MFloat4x4& orientation = Identity<MFloat4x4>(),
            Float brightness = One<Float>()
        );

        // The shader's image in its projection with its sampler, turned and brightened anew
        EnvironmentShader(const EnvironmentShader& shader, const MFloat4x4& orientation, Float brightness);

        ~EnvironmentShader() override;

        spectral::Spectrum sample(const SceneShader& sceneShader, const BackgroundQuery& query) const noexcept override;

        [[nodiscard]] Float4 meanRGB() const noexcept override;

        [[nodiscard]] bool samplesImage() const noexcept override;

        // The linear sRGB radiance towards a unit direction, brightened: the image's at its point, or its mean over a
        // cone of the angle spread (radians) around the direction
        [[nodiscard]] Float4 rgb(const Float4& direction, Float spread = Zero<Float>()) const noexcept;

        // Whether it shows that image in that projection (its sampler would be the same)
        [[nodiscard]] bool shows(
            const HDRImage& image, EnvironmentProjection imageProjection, Float imageHorizonRadius
        ) const noexcept;
    };
}
