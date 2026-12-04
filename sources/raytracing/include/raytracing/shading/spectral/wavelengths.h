#pragma once

#include <vectorization.h>

namespace raytracer::spectral
{
    using namespace vectorization;

    inline constexpr auto LAMBDA_MIN = static_cast<Float>(380);
    inline constexpr auto LAMBDA_MAX = static_cast<Float>(780);
    inline constexpr auto LAMBDA_RANGE = static_cast<Float>(400);
    inline constexpr ASizeT SPECTRAL_SAMPLES = 8;
    inline constexpr Float DELTA_LAMBDA = LAMBDA_RANGE / static_cast<Float>(SPECTRAL_SAMPLES);

    using SpectralVector = Float8;

    [[nodiscard]] Float wrapToVisible(Float lambda) noexcept;

    Float8 wavelengthsAt(Float heroLambda) noexcept;
}
