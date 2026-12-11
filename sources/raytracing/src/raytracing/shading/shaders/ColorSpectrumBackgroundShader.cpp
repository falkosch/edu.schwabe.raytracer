#include "raytracing/shading/shaders/ColorSpectrumBackgroundShader.h"
#include "../../../stdafx.h"

#include "raytracing/shading/SpectralContext.h"

namespace raytracer
{
    ColorSpectrumBackgroundShader::ColorSpectrumBackgroundShader(const UInt_32 spectrumIn, const Float scaleIn) noexcept
        : spectrum(spectrumIn), scale(scaleIn)
    {
    }

    ColorSpectrumBackgroundShader::~ColorSpectrumBackgroundShader() = default;

    spectral::Spectrum
    ColorSpectrumBackgroundShader::sample(const SceneShader&, const BackgroundQuery& query) const noexcept
    {
        return query.spectralContext.colorSpectrum(spectrum) * scale;
    }
}
