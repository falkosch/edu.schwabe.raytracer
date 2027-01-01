#pragma once

#include "Color.h"
#include "LampHeat.h"
#include "LightModel.h"

#include <raytracing/shading/LightInfo.h>
#include <vectorization.h>

#include <optional>

namespace scenemodel
{
    using namespace vectorization;

    // The lumens per watt of a lamp of the colour, by its kind: a blackbody's and illuminant A's what Planck's law
    // gives a filament of the 81 % of its power that it radiates (2856 K: 14), a gas discharge's by the share of its
    // power that leaves as light, an LED's for all other colours (a white one's about 100, a green one's more, a blue
    // one's less: the eye decides)
    [[nodiscard]] Float lampEfficacy(const Color& color);

    // Where the rest of its power goes, by its efficacy (lm/W, above 0; none: the kind's)
    [[nodiscard]] LampHeat lampHeat(const Color& color, std::optional<Float> efficacy);

    // How much a directional light, a sun, radiates in all per what its spectrum has from 350 to 1100 nm
    [[nodiscard]] Float sunInfrared(const Color& color);

    // The share of what a lamp radiates that its fixture takes and that warms it: a gel what it doesn't let through
    // (by the light's spectrum from 350 to 1100 nm through the gel's), and with the compiled light (may be null) a
    // spot's black hull what doesn't leave through the shutter (the emitter's light by the cosine, from points all over
    // it; a mirrored hull what its lining doesn't reflect, the rest counts as leaving), a honeycomb what its cells
    // take (a spot's, a softbox's). Not counted: a tilt, a lens, barn doors, a gobo, images on the light
    [[nodiscard]] Float fixtureShare(const LightModel& light, const raytracer::LightInfo* compiled = nullptr);

    // The power (W per square metre of its surface) that warms a light's glowing object, per lux under which a white
    // surface shows as white: what isn't radiated, and what the fixture takes of the rest (fixtureShare). The area:
    // that of its whole surface, over which the heat spreads
    [[nodiscard]] Float
    lampPower(const LightModel& light, Float area, const raytracer::LightInfo* compiled = nullptr);

    // The surface of a spot's hull, of its emitter and its opening
    [[nodiscard]] Float hullArea(const raytracer::SpotLightGeometry& spot) noexcept;
}
