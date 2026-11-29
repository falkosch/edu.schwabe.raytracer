#pragma once

namespace scenemodel
{
    // The kinds of material: each sets the material channels from a few parameters (MaterialModel)
    enum class MaterialType
    {
        // Lambertian surface without highlights: diffuse color
        Matte,
        // Diffuse color under a clear coat: highlights and reflections of the specular F0 and the roughness
        Plastic,
        // Conductor: its color is the reflectance at normal incidence (F0), no diffusion
        Metal,
        // Refracting medium of the index (ior), absorbing along its absorption lengths
        Dielectric,
        // Self-lit surface of the color, which doesn't light other objects (lights do)
        Emissive,
    };
}
