#pragma once

#include "spectral/wavelengths.h"

namespace raytracer
{
    using namespace vectorization;

    // Whether the shadow rays to an area light so far all reached it, or none did: the light is then taken as wholly
    // seen or wholly hidden, and the hit takes no more rays to it (RaytraceBaseParameters::areaLightFirstRays). A ray
    // through a transmissive object (a share of the light) doesn't agree with any.
    struct ShadowAgreement
    {
        bool lit{true};
        bool hidden{true};

        // adds a ray's lit fraction of the light
        void add(const spectral::SpectralVector& fraction) noexcept;

        [[nodiscard]] bool unanimous() const noexcept;
    };
}
