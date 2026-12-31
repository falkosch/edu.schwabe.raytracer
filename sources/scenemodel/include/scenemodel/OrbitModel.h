#pragma once

#include <vectorization.h>

namespace scenemodel
{
    using namespace vectorization;

    // An orbit in the sky, an ellipse, by what makes it: where a moon, a planet or a second sun stands follows from it
    // and the time (celestialPlaces). The defaults are the Moon's
    struct OrbitModel
    {
        // From the middle of what it circles, the mean of the least and the greatest one (km, above 0)
        Float distance{static_cast<Float>(384400)};
        // How long it takes against the stars (days, above 0)
        Float period{static_cast<Float>(27.3217)};
        // Its plane (degrees): tilted against the plane that the planet circles its sun in (0 to 180, beyond 90 it runs
        // backwards), and where it crosses that plane northwards, the longitude from the vernal equinox
        Float inclination{static_cast<Float>(5.14)};
        Float node{static_cast<Float>(125)};
        // Where on it the year begins: degrees along it from that crossing, as if it went at an even pace
        Float start{static_cast<Float>(93)};
        // How far from a circle it is (0 to below 1): it comes nearer by this share of the distance and goes as much
        // farther, faster when it is near
        Float eccentricity{static_cast<Float>(0.0549)};
        // Where it comes nearest: degrees along it from that crossing
        Float nearest{static_cast<Float>(318)};

        // The Earth's around the Sun, seen from the Earth: as in 2000 (the Astronomical Almanac's low-precision
        // elements), the period the tropical year, the calendar's. Its plane is that of the longitudes
        [[nodiscard]] static OrbitModel earths() noexcept
        {
            return {
                static_cast<Float>(149597870.7), static_cast<Float>(365.2422), Zero<Float>(), Zero<Float>(),
                static_cast<Float>(279.96718), static_cast<Float>(0.016709), static_cast<Float>(282.932)
            };
        }

        [[nodiscard]] bool operator==(const OrbitModel& other) const noexcept = default;
    };
}
