#pragma once

#include "HeatConduction.h"
#include "SurfaceBalance.h"

#include <vectorization.h>

namespace raytracer
{
    using namespace vectorization;

    // What a hit's temperature comes from (ObjectShader::surfaceHeatAt)
    struct SurfaceHeat
    {
        SurfaceBalance balance;

        // Whether the surface keeps the balance's inside temperature whatever warms it
        bool held{};

        // What it takes up without the light: a lamp's own heat (W / m^2)
        Float power{};

        // What lies behind the surface, where its heat goes and comes from
        HeatConduction conduction;

        // The pattern of an object without a temperature: kelvins on top of what it settles at
        Float offset{};

        // The temperature (kelvins) with that many watts per square metre of light absorbed
        [[nodiscard]] Float temperature(Float absorbed) const noexcept;

        // SurfaceBalance::radiatedShare; none of a surface that is held at its temperature
        [[nodiscard]] Float radiatedShare(Float kelvin) const noexcept;
    };
}
