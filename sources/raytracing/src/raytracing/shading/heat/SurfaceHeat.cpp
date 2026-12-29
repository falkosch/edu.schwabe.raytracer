#include "raytracing/shading/heat/SurfaceHeat.h"
#include "../../../stdafx.h"

namespace raytracer
{
    Float SurfaceHeat::temperature(const Float absorbed) const noexcept
    {
        return (held ? balance.inside : balance.temperature(power + absorbed)) + offset;
    }

    Float SurfaceHeat::radiatedShare(const Float kelvin) const noexcept
    {
        return held ? Zero<Float>() : balance.radiatedShare(kelvin);
    }
}
