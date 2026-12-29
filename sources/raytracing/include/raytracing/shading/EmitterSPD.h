#pragma once

#include "LightInfo.h"
#include "spectral/spectrum.h"
#include "spectral/WavelengthRange.h"
#include "spectral/wavelengths.h"

namespace raytracer
{
    using namespace vectorization;

    // Evaluates a light's spectral power distribution at the given hero-sampled wavelengths,
    // dispatching on LightInfo::kind. Returns a Spectrum scaled by LightInfo::intensity for
    // the non-RGB kinds (factories normalize so brightness=X yields Y=X). A banded spectrum is taken as its mean
    // weighted by a tent of the half-width (nm) around each wavelength within the range (CumulativeSpectrum::meanAt).
    spectral::Spectrum sampleEmitter(
        const LightInfo& light, const Float8& wavelengths, Float bandwidth = spectral::DELTA_LAMBDA,
        const spectral::WavelengthRange& range = spectral::WavelengthRange()
    ) noexcept;
}
