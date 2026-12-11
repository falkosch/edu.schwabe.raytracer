#pragma once

#include "../SceneShader.h"

namespace raytracer
{
    class RGBBackgroundShader final : public SceneShader::BackgroundShader
    {
        // its colour's upsampling, prepared (spectral::unboundedColour): every ray that leaves the scene takes it
        Float4 prepared;

    public:
        explicit RGBBackgroundShader(const RGBS& c) noexcept;

        ~RGBBackgroundShader() override;

        spectral::Spectrum sample(const SceneShader& sceneShader, const BackgroundQuery& query) const noexcept override;
    };
}
