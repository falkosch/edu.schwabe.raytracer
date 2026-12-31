#pragma once

#include "../HosekWilkieSky.h"

#include <vectorization.h>

namespace raytracer::sky
{
    using namespace vectorization;

    // What a ray sees of the clouds: their light with the air before them, what is left of the clear sky's light (that
    // of the air before and between them, and behind them what they let through; less than all of it high up; of a ray
    // that falls the light of the sky at the horizon below it), both per band of the sky's model, and the share of the
    // light from behind them that passes them, without the air's part
    struct CloudView
    {
        HosekWilkieSky::BandBlocks light{Zero<Float8>(), Zero<Float8>()};
        HosekWilkieSky::BandBlocks ofSky{One<Float8>(), One<Float8>()};
        Float transmittance{One<Float>()};
    };
}
