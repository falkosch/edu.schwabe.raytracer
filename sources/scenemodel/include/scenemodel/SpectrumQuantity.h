#pragma once

namespace scenemodel
{
    // What a spectrum file's values are: fractions of the light (a reflectance or transmittance: within 0 and 1) or
    // a light's spectral power (an emission: 0 or more, in any unit)
    enum class SpectrumQuantity
    {
        Fraction,
        Power
    };
}
