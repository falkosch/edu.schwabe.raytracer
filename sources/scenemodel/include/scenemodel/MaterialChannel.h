#pragma once

#include <vectorization.h>

namespace scenemodel
{
    using namespace vectorization;

    // The material channels a MaterialModel can override (the refraction indices follow its ior)
    enum class MaterialChannel
    {
        Diffusion,
        Reflectance,
        Specular,
        Roughness,
        Transmittance,
        Emittance,
        // the mean free paths of subsurface scattering, in scene units
        Subsurface,
    };

    inline constexpr ASizeT MaterialChannelCount = 7;
}
