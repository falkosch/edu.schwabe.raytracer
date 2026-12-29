#pragma once

#include <vectorization.h>

namespace scenemodel
{
    using namespace vectorization;

    // A circular orbit in the sky, by what makes it: where a moon, a planet or a second sun stands follows from it and
    // the time (celestialPlaces). The defaults are the Moon's
    struct OrbitModel
    {
        // From the middle of what it circles (km, above 0)
        Float distance{static_cast<Float>(384400)};
        // How long it takes against the stars (days, above 0)
        Float period{static_cast<Float>(27.3217)};
        // Its plane (degrees): tilted against the plane that the planet circles its sun in (0 to 180, beyond 90 it runs
        // backwards), and where it crosses that plane northwards, the longitude from the vernal equinox
        Float inclination{static_cast<Float>(5.14)};
        Float node{static_cast<Float>(125)};
        // Where on it the year begins: degrees along it from that crossing
        Float start{static_cast<Float>(93)};

        [[nodiscard]] bool operator==(const OrbitModel& other) const noexcept = default;
    };
}
