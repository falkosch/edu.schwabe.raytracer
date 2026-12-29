#include "raytracing/shading/shaders/ColorEnvironmentShader.h"
#include "../../../stdafx.h"

#include "raytracing/shading/color/rgb_luminance.h"

namespace raytracer
{
    namespace
    {
        // The sampler of a radiance that is the same in every direction, built on its first use
        [[nodiscard]] const std::shared_ptr<const EnvironmentSampler>& evenDirections()
        {
            static const auto Directions =
                std::make_shared<const EnvironmentSampler>([](const Float4&) { return One<Float>(); });
            return Directions;
        }
    }

    ColorEnvironmentShader::ColorEnvironmentShader(
        std::unique_ptr<const SceneShader::BackgroundShader> shownIn, const Float4& rgb
    )
        : EnvironmentLight(Identity<MFloat4x4>(), color::rgbLuminance(rgb)), shown(std::move(shownIn)), radiance(zeroW(rgb))
    {
        setDirections(evenDirections());
    }

    ColorEnvironmentShader::~ColorEnvironmentShader() = default;

    spectral::Spectrum
    ColorEnvironmentShader::sample(const SceneShader& sceneShader, const BackgroundQuery& query) const noexcept
    {
        return shown->sample(sceneShader, query);
    }

    bool ColorEnvironmentShader::samplesImage() const noexcept
    {
        return shown->samplesImage();
    }

    bool ColorEnvironmentShader::showsPoints() const noexcept
    {
        return shown->showsPoints();
    }

    Float ColorEnvironmentShader::passesDiscs(const BackgroundQuery& query, const Float distance) const noexcept
    {
        return shown->passesDiscs(query, distance);
    }

    Float4 ColorEnvironmentShader::meanRGB() const noexcept
    {
        return radiance;
    }
}
