#pragma once

#include <vectorization.h>

namespace shading
{
    using namespace vectorization;

    // The Fresnel reflectance of a conductor of the complex index n + ik (from vacuum) for unpolarized light, by the
    // exact equations (the mean of the s- and p-polarized reflectances; Born and Wolf's real form, as pbrt's
    // FrConductor), lane-wise: one wavelength's index and cosine per lane, the cosine between the normal and the
    // direction to the viewer within [0, 1]. 1 at a grazing angle, ((n - 1)^2 + k^2) / ((n + 1)^2 + k^2) along the
    // normal; with k = 0 a dielectric's fresnelReflectance
    [[nodiscard]] Float8 conductorReflectance(const Float8& cosine, const Float8& n, const Float8& k) noexcept;
}
