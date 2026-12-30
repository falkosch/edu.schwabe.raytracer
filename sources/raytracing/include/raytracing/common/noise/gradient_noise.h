#pragma once

#include "NoiseLanes.h"

namespace raytracer
{
    using namespace vectorization;

    // Perlin's gradient noise (Perlin 2002, "Improving Noise") at 8 points, each lane with a seed of its own: a random
    // slope at each corner of the unit cells, between them by his quintic, so that the noise and its gradient are
    // smooth. 0 at the corners and on average, its largest values about 1. The slopes come from integer hashes, no
    // table: the same with every compiler, and faster than eight gathers. The gradient is the noise's own (by its
    // derivative), not differences of it.
    [[nodiscard]] NoiseLanes gradientNoise(const Float3x8& points, const UInt8_32& seeds) noexcept;

    // What the noise's values typically reach: their standard deviation over space, the mean of their absolute values
    // and the deviation of those, measured
    inline constexpr auto GradientNoiseDeviation = static_cast<Float>(0.191);
    inline constexpr auto GradientNoiseMeanAbsolute = static_cast<Float>(0.1535);
    inline constexpr auto GradientNoiseAbsoluteDeviation = static_cast<Float>(0.1137);
}
