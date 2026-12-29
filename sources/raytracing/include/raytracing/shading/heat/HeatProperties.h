#pragma once

#include "HeatConduction.h"

#include <vectorization.h>

#include <optional>

namespace raytracer
{
    using namespace vectorization;

    // A material in the thermal infrared (8 to 14 micrometres), where its colours tell nothing: how much it emits of
    // what a blackbody of its temperature does, seen along its normal; the rest is what it reflects (Kirchhoff), more
    // or less of it by the direction (HeatReflection)
    struct HeatProperties
    {
        // Paint, wood, stone, skin, glass and water: 0.9 to 0.98
        Float emissivity{static_cast<Float>(0.95)};

        // The most of the reflection that is the surface's own, a mirror's or a glossy one (the Fresnel reflectance
        // along the normal: about 0.04 for what isn't a metal); the rest of what it doesn't emit is diffuse. 1: all
        // of it, a metal
        Float specular{};

        // Whether it is a metal, which emits more to the sides than along its normal; what isn't emits less there
        bool metal{};

        // The emissivity of the part that its metalness makes a metal (ObjectShader::Material::metalness)
        Float metalEmissivity{static_cast<Float>(0.05)};

        // The watts that heat it per lumen that its emittance channel emits: what a glowing surface, a screen, turns
        // into heat instead of light (with HeatSurroundings::illuminance)
        Float wattsPerLumen{};

        // The refraction index of what heat radiation passes: germanium (4), polyethylene film (1: neither bends nor
        // reflects). None: opaque, as glass and water are there
        std::optional<Float> refractionIndex;

        // What lies behind the surface, in which its heat spreads and stays; none: each point settles by itself at once
        HeatConduction conduction;
    };
}
