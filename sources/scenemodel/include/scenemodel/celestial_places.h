#pragma once

#include "BackgroundModel.h"
#include "CelestialPlaces.h"

namespace scenemodel
{
    using namespace vectorization;

    // The planet's radius (km), the Earth's
    constexpr auto PlanetRadius = static_cast<Float>(6371);

    // The celestial equator in the scene, over the sky's place at its time: the matrix's columns are the directions on
    // it at the right ascensions 0 (the vernal equinox) and 90 degrees, and the celestial pole, which stands as high as
    // the latitude, towards north. They turn about it by the sidereal time
    [[nodiscard]] MFloat4x4 equatorialFrame(const BackgroundModel& background) noexcept;

    // Where the suns, moons and planets stand at the sky's place and time: the first sun by the planet's own orbit
    // (sunPosition), the others by theirs. Moons are seen from the ground, not from the planet's middle: near ones move
    // against the stars as the planet turns
    [[nodiscard]] CelestialPlaces celestialPlaces(const BackgroundModel& background);
}
