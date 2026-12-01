#pragma once

#include "NoiseGenerator.h"

namespace raytracer {
  using namespace vectorization;

  class SimplexNoiseGenerator : public NoiseGenerator {
  public:
    SimplexNoiseGenerator(unsigned int seed);

    ~SimplexNoiseGenerator() override {
    }

    Float noise(Float v) const override;
    Float noise(const Float4 &v) const override;
    Float noise2(const Float4 &v) const override;
    Float noise3(const Float4 &v) const override;
    Float noise4(const Float4 &v) const override;
    Float deviation() const override;

  protected:
    static constexpr ASizeT N = 8, B = 256;

    Int simplexGrid[N];

    // The sum of the kernels of the simplex's four corners, one per lane: their offsets from the point (the
    // corners' vectors) and their hashes
    Float kernels(const Float4x4 &offsets, const Int4 &hashes) const;

    Int shuffle(const Int3 &ijk) const;
  };
}
