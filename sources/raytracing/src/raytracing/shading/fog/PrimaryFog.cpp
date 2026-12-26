#include "raytracing/shading/fog/PrimaryFog.h"
#include "../../../stdafx.h"

namespace raytracer
{
    PrimaryFog::PrimaryFog() noexcept
        : shift(), light(spectral::Spectrum::zero()), expected(), depth()
    {
    }
}
