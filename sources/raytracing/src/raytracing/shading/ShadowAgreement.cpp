#include "raytracing/shading/ShadowAgreement.h"
#include "../../stdafx.h"

namespace raytracer
{
    void ShadowAgreement::add(const spectral::SpectralVector& fraction) noexcept
    {
        lit = lit && allTrue(fraction == One<spectral::SpectralVector>());
        hidden = hidden && allTrue(fraction == Zero<spectral::SpectralVector>());
    }

    bool ShadowAgreement::unanimous() const noexcept
    {
        return lit || hidden;
    }
}
