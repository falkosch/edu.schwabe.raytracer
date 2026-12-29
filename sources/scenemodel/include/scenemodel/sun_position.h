#pragma once

#include "SunPosition.h"

namespace scenemodel
{
    using namespace vectorization;

    // The sun's position seen from a latitude (degrees, north positive), on a day of the year (1: January 1; fractions
    // count) at a local mean solar time (hours: the planet's turn, 12 when the mean sun culminates), on a planet in the
    // Earth's orbit with an axial tilt (degrees, within [0, 180]: the Earth's 23.44; beyond 90 the planet turns against
    // its orbit). The orbit is an ellipse (Kepler's equation, the Earth's eccentricity and perihelion of 2000): the
    // true sun runs ahead of the mean sun and falls behind it, and the tilt turns its path against the equator, which
    // brings the seasons; together they make noon wander by the equation of time (up to 16 minutes) and the noon sun
    // draw the analemma over the year. Without the atmosphere's refraction. For the Earth within 0.01 degrees of the
    // Astronomical Almanac's formula.
    [[nodiscard]] SunPosition sunPosition(Float latitude, Float day, Float time, Float axialTilt) noexcept;

    // The right ascension (degrees, within [0, 360)) of the stars that culminate then: how far the planet has turned
    // under them. A day of the stars is 4 minutes shorter than the sun's, so they rise earlier every day
    [[nodiscard]] Float siderealTime(Float day, Float time, Float axialTilt) noexcept;
}
