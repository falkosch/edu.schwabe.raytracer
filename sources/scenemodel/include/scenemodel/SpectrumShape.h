#pragma once

#include "SpectralBand.h"
#include "SpectralEdge.h"

#include <vector>

namespace scenemodel
{
    // A parametric spectrum, a colour's spectrum without a table of its own (SpectrumTable::ofShape): its bands summed
    // (1 without bands), times its edges, at least 0. A filter's transmittance (a cut-on edge, a cut-off edge, both: a
    // band-pass filter), a narrow emitter's power (bands: an RGB LED's three)
    struct SpectrumShape
    {
        std::vector<SpectralBand> bands;
        std::vector<SpectralEdge> edges;

        [[nodiscard]] bool operator==(const SpectrumShape&) const = default;

        // The values at the wavelengths (nm)
        [[nodiscard]] Float8 at(const Float8& wavelengths) const noexcept;
    };
}
