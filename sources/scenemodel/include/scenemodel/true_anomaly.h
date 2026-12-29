#pragma once

namespace scenemodel
{
    // How far something has gone along its elliptical orbit, seen from what it circles: the angle from the nearest
    // point (radians, within [-pi, pi]) at a mean anomaly, the angle that it would have gone by then at an even pace
    // (radians). eccentricity: 0, a circle, to below 1. By Kepler's equation
    [[nodiscard]] double trueAnomaly(double meanAnomaly, double eccentricity) noexcept;
}
