#pragma once

#include <vectorization.h>

namespace scenemodel
{
    using namespace vectorization;

    // The scene model has its temperatures in degrees Celsius, the raytracer in kelvins
    constexpr auto AbsoluteZero = static_cast<Float>(-273.15);

    [[nodiscard]] Float kelvinOf(Float celsius) noexcept;
    [[nodiscard]] Float celsiusOf(Float kelvin) noexcept;
}
