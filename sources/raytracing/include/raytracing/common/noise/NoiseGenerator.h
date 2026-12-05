#pragma once

#include <vectorization.h>

namespace raytracer {
  using namespace vectorization;

  class NoiseGenerator {
  public:
    virtual ~NoiseGenerator() = default;

    [[nodiscard]] virtual Float noise(Float v) const noexcept = 0;
    [[nodiscard]] virtual Float noise(const Float4 &v) const noexcept = 0;
    [[nodiscard]] virtual Float noise2(const Float4 &v) const noexcept = 0;
    [[nodiscard]] virtual Float noise3(const Float4 &v) const noexcept = 0;
    [[nodiscard]] virtual Float noise4(const Float4 &v) const noexcept = 0;

    // The standard deviation of noise3 over space (its mean is 0): what one octave's values typically reach
    [[nodiscard]] virtual Float deviation() const noexcept = 0;
  };
}
