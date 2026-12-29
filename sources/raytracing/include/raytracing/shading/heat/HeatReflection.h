#pragma once

#include "HeatProperties.h"

#include <vectorization.h>

namespace raytracer
{
    using namespace vectorization;

    // How a surface reflects heat radiation (8 to 14 micrometres) and, by Kirchhoff's law, emits it, by the direction.
    // Along its normal it reflects what it doesn't emit: the specular lobe its F0, the diffuse base the rest, under the
    // lobe. Towards grazing angles both depend on what it is. The lobe of what isn't a metal reflects more there, as
    // Schlick's curve does: water and glass show the sky at the horizon. A metal reflects less first, down to its
    // pseudo-Brewster angle, close to grazing: polished metal of the emissivity 0.05 has 0.15 at 82 degrees. That is
    // F82-tint's curve, through the exact reflectance there of an index that Drude's law gives a metal of that
    // emissivity in the infrared (n = k, the emissivity along the normal about 2 / n: Hagen and Rubens 1903). Over all
    // directions it emits what the exact curve does within a tenth
    struct HeatReflection
    {
        // The specular lobe's reflectance along the normal (F0), and at F82-tint's edge (SpecularFresnel::EdgeCosine)
        // where a part of it is a metal's (edged)
        Float specular{};
        Float edge{};
        bool edged{};

        // The diffuse base's under the lobe
        Float diffusion{};

        // The share of a blackbody's heat radiation that it emits into all directions together: what it loses
        // (SurfaceBalance). A metal's is up to a third more than along its normal, that of what has a lobe and is no
        // metal a twentieth less
        Float emissivity{};

        // The properties' of a surface of which that share is the metal part (0 to 1)
        [[nodiscard]] static HeatReflection of(const HeatProperties& properties, Float metalness) noexcept;

        // The reflectance at F82-tint's edge of a metal that has the emissivity along its normal: below about 0.83, the
        // most that an index n = k gives; above it Schlick's curve
        [[nodiscard]] static Float metalEdge(Float emissivity) noexcept;
    };
}
