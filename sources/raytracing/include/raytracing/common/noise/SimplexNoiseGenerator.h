#pragma once

#include "NoiseGenerator.h"

namespace raytracer {
  using namespace vectorization;

  class SimplexNoiseGenerator : public NoiseGenerator {
  public:
    explicit SimplexNoiseGenerator(unsigned int seed) noexcept;

    ~SimplexNoiseGenerator() override = default;

    [[nodiscard]] Float noise(Float v) const noexcept override;
    [[nodiscard]] Float noise(const Float4 &v) const noexcept override;
    [[nodiscard]] Float noise2(const Float4 &v) const noexcept override;
    [[nodiscard]] Float noise3(const Float4 &v) const noexcept override;
    [[nodiscard]] Float noise4(const Float4 &v) const noexcept override;
    [[nodiscard]] Float deviation() const noexcept override;

  protected:
    static constexpr ASizeT N = 8, B = 256;

    Int simplexGrid[N];

    // The sum of the kernels of the simplex's four corners, one per lane: their offsets from the point (the
    // corners' vectors) and their hashes
    [[nodiscard]] static Float kernels(const Float4x4 &offsets, const Int4 &hashes) noexcept;

    [[nodiscard]] Int shuffle(const Int3 &ijk) const noexcept;
  };
}
