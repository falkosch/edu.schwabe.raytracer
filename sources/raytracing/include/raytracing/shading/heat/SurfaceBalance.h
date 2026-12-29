#pragma once

#include <vectorization.h>

namespace raytracer
{
    using namespace vectorization;

    // What a surface's temperature settles at (its steady state): what it takes up of light and of its own power it
    // loses to the air, by heat radiation to surroundings of the air's temperature, and to what lies behind it.
    // Surroundings that are warmer or colder than the air come on top (radiatedShare)
    struct SurfaceBalance
    {
        // the air's temperature, and that of what lies behind the surface (kelvin)
        Float air{};
        Float inside{};

        // What passes per square metre and kelvin (W / (m^2 K)): to the air, by its wind, and to the inside, by what
        // lies between (0: insulated, nothing)
        Float convection{};
        Float conductance{};

        // of a blackbody's heat radiation, into all directions
        Float emissivity{};

        // What still air takes besides, by the flow that a surface starts which is warmer or colder than it: these
        // times the cube root of the difference (W / (m^2 K^(4/3))). By the surface's tilt (setBuoyancy): warm air
        // leaves a warm floor, and stays below a warm ceiling
        Float rising{};
        Float sinking{};

        // Sets both for a surface whose normal has that cosine to the upright, by Walton's fits (1983, as EnergyPlus'
        // TARP algorithm has them: 9.482 / (7.283 - |cos|) where the air may leave, 1.81 / (1.382 + |cos|) where it
        // can't, 1.3 at a wall), times the share of the flow there is
        void setBuoyancy(Float upwards, Float share) noexcept;

        // The temperature (kelvins) at which it loses the watts per square metre that it takes up (below 0: that it
        // lacks). Exactly the air's where nothing drives it
        [[nodiscard]] Float temperature(Float power) const noexcept;

        // The share of what it takes up on top that leaves it as heat radiation, at the temperature: the rest goes to
        // the air and inside, as all of them grow with the temperature. So a surface sends that share of the heat
        // radiation it absorbs from warmer surroundings back into all directions: two thirds of it in still air. (By
        // the band that the camera sees as by all of it: exact for surroundings near its temperature, and little off
        // up to 600 kelvins)
        [[nodiscard]] Float radiatedShare(Float kelvin) const noexcept;

        // What it loses per square metre and kelvin of difference about the temperature, to the air and by its
        // radiation, and with what passes inside (W / (m^2 K)): still air's flow is that of 10 kelvins at least, as
        // near the air's temperature what warms the surface next decides
        [[nodiscard]] Float airLosses(Float kelvin) const noexcept;
        // The air's part of them alone: what it takes from a surface of the temperature, or gives one that is colder
        // than it (warm air around it: HeatPlumes)
        [[nodiscard]] Float convected(Float kelvin) const noexcept;
        [[nodiscard]] Float losses(Float kelvin) const noexcept;
    };
}
