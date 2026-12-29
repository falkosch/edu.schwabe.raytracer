#include "vectorization_tests.h"

#include <cmath>

namespace vectorization::test {
  TEST_CLASS(SignTest) {
  public:
    TEST_METHOD(givesTheSignInEveryWidth) {
      const auto nan = std::copysign(NotANumber<Float_32>(), 1.0f);
      // zeros give 0, NaN 1 with its sign
      const auto given = opaque(_mm_setr_ps(-2.0f, 0.0f, nan, -nan));
      alignas(XMM_ALIGNMENT) std::array<Float_32, VectorSizes::W> quarter{};
      _mm_store_ps(quarter.data(), sign(given));
      Assert::AreEqual(std::array{-1.0f, 0.0f, 1.0f, -1.0f}, quarter, L"128 bits", LINE_INFO());
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
      alignas(YMM_ALIGNMENT) std::array<Float_32, VectorSizes::X8> whole{};
      _mm256_store_ps(whole.data(), sign(joinHalves(given, given)));
      for (auto lane = Zero<ASizeT>(); lane < whole.size(); ++lane) {
        Assert::AreEqual(quarter[lane % quarter.size()], whole[lane], L"256 bits", LINE_INFO());
      }

      const auto wideNan = std::copysign(NotANumber<Float_64>(), 1.0);
      alignas(YMM_ALIGNMENT) std::array<Float_64, VectorSizes::W> doubles{};
      _mm256_store_pd(doubles.data(), sign(opaque(_mm256_setr_pd(-2.0, 0.0, wideNan, -wideNan))));
      Assert::AreEqual(std::array{-1.0, 0.0, 1.0, -1.0}, doubles, L"doubles", LINE_INFO());
#endif
    }
  };
}
