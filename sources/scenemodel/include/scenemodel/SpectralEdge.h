#pragma once

#include <vectorization.h>

namespace scenemodel
{
    using namespace vectorization;

    // An edge of a parametric spectrum (SpectrumShape): a logistic step from the value below it to the value above it,
    // halfway at its wavelength in nm, over its width in nm from a tenth of the step to nine tenths (0: a sharp step).
    // A cut-on (long-pass) filter's edge rises, a cut-off (short-pass) filter's falls
    struct SpectralEdge
    {
        Float wavelength{static_cast<Float>(500)};
        Float width{static_cast<Float>(20)};
        Float below{};
        Float above{One<Float>()};

        [[nodiscard]] bool operator==(const SpectralEdge&) const = default;
    };
}
