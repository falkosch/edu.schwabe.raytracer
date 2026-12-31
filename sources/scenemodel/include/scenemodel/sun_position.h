#pragma once

#include "OrbitModel.h"
#include "SunPosition.h"

namespace scenemodel
{
    using namespace vectorization;

    // The sun's position seen from a latitude (degrees, north positive), on a day of the year (1: January 1; fractions
    // count) at a local mean solar time (hours: the planet's turn, 12 when the mean sun culminates), on a planet with
    // an axial tilt (degrees, within [0, 180]: the Earth's 23.44; beyond 90 the planet turns against its orbit) and an
    // orbit (year: the sun's as seen from it, SunModel::orbit of the first sun). The orbit is an ellipse (Kepler's
    // equation): the true sun runs ahead of the mean sun and falls behind it, and the tilt turns its path against the
    // equator, which brings the seasons; together they make noon wander by the equation of time (the Earth's up to 16
    // minutes) and the noon sun draw the analemma over the year. Without the atmosphere's refraction. For the Earth
    // within 0.01 degrees of the Astronomical Almanac's formula.
    [[nodiscard]] SunPosition sunPosition(
        Float latitude, Float day, Float time, Float axialTilt, const OrbitModel& year = OrbitModel::earths()
    ) noexcept;

    // The right ascension (degrees, within [0, 360)) of the stars that culminate then: how far the planet has turned
    // under them. The Earth's day of the stars is 4 minutes shorter than the sun's, so they rise earlier every day
    [[nodiscard]] Float
    siderealTime(Float day, Float time, Float axialTilt, const OrbitModel& year = OrbitModel::earths()) noexcept;
}
