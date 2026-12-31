#include "raytracing/shading/sky/clouds/CloudNoises.h"
#include "../../../../stdafx.h"

#include <shading/sampling.h>

namespace raytracer::sky
{
    CloudNoises::CloudNoises(const UInt_32 seed)
        : wisps(shading::deriveSeed(seed, Zero<UInt_32>())), billows(shading::deriveSeed(seed, One<UInt_32>()))
    {
    }
}
