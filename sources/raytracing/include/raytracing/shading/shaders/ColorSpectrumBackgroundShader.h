#pragma once

#include "../SceneShader.h"

namespace raytracer
{
    // A background of one of the scene's colour spectra (SceneShader::addColorSpectrum: a colour picked as a measured
    // spectrum, as the light of D65 through it, or as a lamp, a narrow band or a measured emission) times a scale (the
    // background's brightness), from every direction: the context's mean over each wavelength's tent
    // (SpectralContext::colorSpectrum), computed once per context
    class ColorSpectrumBackgroundShader final : public SceneShader::BackgroundShader
    {
        UInt_32 spectrum;
        Float scale;

    public:
        ColorSpectrumBackgroundShader(UInt_32 spectrum, Float scale) noexcept;

        ~ColorSpectrumBackgroundShader() override;

        spectral::Spectrum sample(const SceneShader& sceneShader, const BackgroundQuery& query) const noexcept override;
    };
}
