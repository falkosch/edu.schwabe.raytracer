#pragma once

#include <vectorization.h>

namespace raytracer
{
    // The cosine (x) and the sine (y) of half the sum of two angles between -pi / 2 and pi / 2, given by their sines
    // (x and y of sines); of the angle 0, (1, 0), where the sum is negative. z and w are 0. From the angles' cosines
    // and the sum's, by square roots in lanes: no inverse functions (asin of both, then cos and sin of the half).
    Float4 halfAngleSum(const Float4& sines) noexcept;
}
