#pragma once

#include "complex_ior.h"
#include "metal.h"

#include <vectorization.h>

#include <vector>

namespace raytracer::spectral
{
    using namespace vectorization;

    // The wavelengths of the metals' tables: every MetalTableStep nm from MetalTableFirst to 780 nm
    constexpr auto MetalTableFirst = static_cast<Float>(380);
    constexpr auto MetalTableStep = static_cast<Float>(5);
    constexpr ASizeT MetalTableSize = 81;

    // Those of the metals' reflectances to sensors: from 300 to 1100 nm
    constexpr auto MetalBeyondFirst = static_cast<Float>(300);
    constexpr auto MetalBeyondStep = static_cast<Float>(10);
    constexpr ASizeT MetalBeyondSize = 81;

    // The metal's complex refraction index n + ik at the wavelengths (nm), linear between the tables' values, held
    // beyond 300 and 1100 nm. Measured at room temperature (refractiveindex.info's database, CC0): copper, gold and
    // silver by Johnson and Christy 1972, iron by Johnson and Christy 1974, aluminium by Rakic 1995; resampled to
    // every 5 nm, beyond the visible every 20 nm, linear between the measurements (16 to 52 nm apart, aluminium's 30 to
    // 56)
    [[nodiscard]] ComplexIOR metalIOR(Metal metal, const Float8& wavelengths) noexcept;

    // The metal's Fresnel reflectance from vacuum at the cosine to the normal, by the exact equations of its index, at
    // the tables' wavelengths (MetalTableSize values)
    [[nodiscard]] std::vector<Float> metalReflectances(Metal metal, Float cosine);

    // The same from the ultraviolet to the near infrared (MetalBeyondSize values): silver turns dark below 330 nm, gold
    // and copper are as bright as silver in the infrared
    [[nodiscard]] std::vector<Float> metalReflectancesBeyond(Metal metal, Float cosine);
}
