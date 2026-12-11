#pragma once

namespace raytracer
{
    // Spectral power distribution model for a light source.
    // RGB: upsample emittance as a light of its colour (spectral::rgbToIlluminant, current default).
    // Blackbody: Planck radiation at temperatureKelvin, scaled by intensity.
    // D65: CIE D65 daylight illuminant SPD, scaled by intensity.
    // IlluminantA: CIE A tungsten illuminant SPD, scaled by intensity.
    // Tabulated: LightInfo::spectrum, scaled by intensity (the sun of a sky).
    // Banded: LightInfo::bands, its mean over the tent each wavelength stands for (SpectralContext::bandwidth), scaled
    // by intensity: a lamp's lines, a narrow band, a phosphor's peaks.
    enum class EmitterKind
    {
        RGB,
        Blackbody,
        D65,
        IlluminantA,
        Tabulated,
        Banded
    };
}
