#include "raytracing/shading/fog/PrimaryFog.h"
#include "../../../stdafx.h"

namespace raytracer
{
    PrimaryFog::PrimaryFog() noexcept
        : shift(), pickShift(), light(spectral::Spectrum::zero()), expected(), depth()
    {
    }
}
