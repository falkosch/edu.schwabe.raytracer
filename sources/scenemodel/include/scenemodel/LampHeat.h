#pragma once

#include <vectorization.h>

namespace scenemodel
{
    using namespace vectorization;

    // Where the power of a lamp goes that doesn't leave it as light (lampHeat)
    struct LampHeat
    {
        // The watts per lumen that warm the lamp itself
        Float bodyWattsPerLumen{};

        // How much it radiates in all per what its spectrum has from 350 to 1100 nm (raytracer::LightInfo::infrared)
        Float infrared{One<Float>()};

        // The watts per lumen that it radiates in all, as light and infrared: what its fixture takes a share of
        // (fixtureShare)
        Float radiatedWattsPerLumen{};
    };
}
