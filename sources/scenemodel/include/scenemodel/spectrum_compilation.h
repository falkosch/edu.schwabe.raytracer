#pragma once

#include "SpectrumTable.h"

#include <raytracing/shading/spectral/CumulativeSpectrum.h>

#include <memory>

namespace scenemodel
{
    // The raytracer's spectra of a measured spectrum (a colour picked as a Spectrum), each by its integral, so that a
    // context's wavelength takes its mean over the tent it stands for (CumulativeSpectrum::meanAt):

    // As a reflectance or transmittance: the table as it is (a material's reflectances, a gel), its values kept within
    // 0 and 1 (with a warning in the log; the files' are, values written into a scene or summed bands may not be): a
    // surface that reflects more light than arrives gives its paths light, and such paths are never cut
    [[nodiscard]] std::shared_ptr<const raytracer::spectral::CumulativeSpectrum>
    reflectanceSpectrum(const SpectrumTable& table);

    // As light: D65 through it, at the luminance of its colour (spectrumXYZ): an emittance, as RGB emittances are the
    // light an sRGB surface of their colour reflects under D65 (spectral::rgbToIlluminant). Values below 0 count as 0,
    // those above 1 stay (more light)
    [[nodiscard]] std::shared_ptr<const raytracer::spectral::CumulativeSpectrum>
    lightThrough(const SpectrumTable& table);

    // The same at luminance 1: a light's colour, whose brightness sets the amount (LightInfo::banded)
    [[nodiscard]] std::shared_ptr<const raytracer::spectral::CumulativeSpectrum>
    unitLightThrough(const SpectrumTable& table);

    // A measured emission (ColorSpace::Emission) as a light's spectrum: the table as it is, linear between its values
    // and 0 beyond them (one value at every visible wavelength), at luminance 1 (CumulativeSpectrum::ofTable)
    [[nodiscard]] raytracer::spectral::CumulativeSpectrum emissionOf(const SpectrumTable& table) noexcept;

    // The same, shared: a light's (LightInfo::banded)
    [[nodiscard]] std::shared_ptr<const raytracer::spectral::CumulativeSpectrum>
    emissionSpectrum(const SpectrumTable& table);
}
