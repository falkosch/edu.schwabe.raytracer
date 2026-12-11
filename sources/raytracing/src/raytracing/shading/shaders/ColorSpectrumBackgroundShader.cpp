#include "raytracing/shading/shaders/ColorSpectrumBackgroundShader.h"
#include "../../../stdafx.h"

#include "raytracing/shading/SpectralContext.h"

namespace raytracer
{
    ColorSpectrumBackgroundShader::ColorSpectrumBackgroundShader(const UInt_32 spectrumIn) noexcept
        : spectrum(spectrumIn)
    {
    }

    ColorSpectrumBackgroundShader::~ColorSpectrumBackgroundShader() = default;

    spectral::Spectrum
    ColorSpectrumBackgroundShader::sample(const SceneShader&, const BackgroundQuery& query) const noexcept
    {
        return query.spectralContext.colorSpectrum(spectrum);
    }
}
