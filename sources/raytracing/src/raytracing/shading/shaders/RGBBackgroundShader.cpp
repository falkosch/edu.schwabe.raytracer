#include "raytracing/shading/shaders/RGBBackgroundShader.h"
#include "../../../stdafx.h"

#include "raytracing/shading/SpectralContext.h"

namespace raytracer
{
    RGBBackgroundShader::RGBBackgroundShader(const RGBS& c) noexcept
        : prepared(spectral::unboundedColour(c.value))
    {
    }

    RGBBackgroundShader::~RGBBackgroundShader() = default;

    spectral::Spectrum RGBBackgroundShader::sample(const SceneShader&, const BackgroundQuery& query) const noexcept
    {
        return query.spectralContext.lightFromColour(prepared);
    }
}
