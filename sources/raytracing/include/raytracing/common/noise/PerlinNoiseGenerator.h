#pragma once

#include "NoiseGenerator.h"

#include <memory>

namespace raytracer
{
  using namespace vectorization;

  class PerlinNoiseGenerator : public NoiseGenerator
  {
    static constexpr ASizeT DefaultPermutationsCount = 256;

    std::unique_ptr<Float4[]> gradients1;
    std::unique_ptr<Float4[]> gradients2;
    std::unique_ptr<Float4[]> gradients3;
    std::unique_ptr<Float4[]> gradients4;
    Int* permutations;

    ASizeT permutationsCount;
    Int iPermutationsCount, iPermutationsCountS1;
    Float fPermutationsCount;

    void setup(const Float& v, Int4& b, Float4& r) const noexcept;

    static Float4 randomGradient(UInt_32& randomState, const Int4& scale, const Int4& offset,
                                 const Float4& normalization) noexcept;

    static Float4 splineCurve(const Float4& t) noexcept;

  public:
    explicit PerlinNoiseGenerator(UInt_64 seed);

    ~PerlinNoiseGenerator() override
    {
      if (permutations)
      {
        auto vp = reinterpret_cast<void*>(permutations);
        vectorization::free(vp);
        permutations = nullptr;
      }
    }

    [[nodiscard]] Float noise(Float v) const noexcept override;
    [[nodiscard]] Float noise(const Float4& v) const noexcept override;
    [[nodiscard]] Float noise2(const Float4& v) const noexcept override;
    [[nodiscard]] Float noise3(const Float4& v) const noexcept override;
    [[nodiscard]] Float noise4(const Float4& v) const noexcept override;
    [[nodiscard]] Float deviation() const noexcept override;
  };
}
