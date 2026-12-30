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
        // the share of the diffuse light that a thin surface sends to its other side
        Translucency,
        // the share of a dielectric's film thickness (MaterialModel::filmThickness): where the film is how thick
        Film,
        // how much of a plastic's surface is a metal of its colour, 0 to 1
        Metalness,
        // the height of the bumps as a share of MaterialModel::bumpHeight, 0 to 1: any channel's values, by their red
        Bump,
    };

    inline constexpr ASizeT MaterialChannelCount = 11;
}
