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
        // Translucent medium, as marble, wax, jade, skin and milk: light that enters leaves around where it entered,
        // spread by its scattering lengths, in the colour (the albedo of all it reflects); under a clear coat as
        // plastic's
        Subsurface,
        // Self-lit surface of the color, which doesn't light other objects (lights do)
        Emissive,
        // Thin surface that lets light through, as leaves, paper and lampshades: matte's diffuse color, and its
        // translucency is the share of the diffuse light that passes to its other side
        Translucent,
    };
}
