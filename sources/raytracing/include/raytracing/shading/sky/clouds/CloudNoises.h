#pragma once

#include "BillowNoise.h"

#include "../../fog/WispNoise.h"

#include <vectorization.h>

namespace raytracer::sky
{
    using namespace vectorization;

    // The noises that the clouds of a seed are made of, a millisecond's work: who changes a layer keeps them
    struct CloudNoises
    {
        WispNoise wisps;
        BillowNoise billows;

        explicit CloudNoises(UInt_32 seed);
    };
}
