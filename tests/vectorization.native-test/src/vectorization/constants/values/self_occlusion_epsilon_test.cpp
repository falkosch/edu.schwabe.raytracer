#include "vectorization_tests.h"

namespace vectorization::test {
  TEST_CLASS(ValueSelfOcclusionEpsilonTest) {
  public:
    TEST_METHOD(returnsFloat_32) {
      Assert::AreNotEqual(0.0f, SelfOcclusionEpsilon<Float_32>());
    }

    TEST_METHOD(returnsFloat_64) {
      Assert::AreNotEqual(0.0, SelfOcclusionEpsilon<Float_64>());
    }

    TEST_METHOD(returnsPackedFloat2_128) {
      constexpr std::array notExpected{0.0, 0.0};
      alignas(YMM_ALIGNMENT) std::array<Float_64, VectorSizes::Y> actual{};
      _mm_store_pd(actual.data(), SelfOcclusionEpsilon<PackedFloat2_128>());
      Assert::AreNotEqual(notExpected, actual);
    }

    TEST_METHOD(returnsPackedFloat4_128) {
      constexpr std::array notExpected{0.0f, 0.0f, 0.0f, 0.0f};
      alignas(YMM_ALIGNMENT) std::array<Float_32, VectorSizes::W> actual{};
      _mm_store_ps(actual.data(), SelfOcclusionEpsilon<PackedFloat4_128>());
      Assert::AreNotEqual(notExpected, actual);
    }

#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    TEST_METHOD(returnsPackedFloat4_256) {
      constexpr std::array notExpected{0.0, 0.0, 0.0, 0.0};
      alignas(YMM_ALIGNMENT) std::array<Float_64, VectorSizes::W> actual{};
      _mm256_store_pd(actual.data(), SelfOcclusionEpsilon<PackedFloat4_256>());
      Assert::AreNotEqual(notExpected, actual);
    }

    TEST_METHOD(returnsPackedFloat8_256) {
      constexpr std::array notExpected{0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f};
      alignas(YMM_ALIGNMENT) std::array<Float_32, VectorSizes::X8> actual{};
      _mm256_store_ps(actual.data(), SelfOcclusionEpsilon<PackedFloat8_256>());
      Assert::AreNotEqual(notExpected, actual);
    }
#endif
  };
}
