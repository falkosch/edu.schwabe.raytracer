#include "vectorization_tests.h"

namespace vectorization::test {
  TEST_CLASS(ValueOneXTest) {
  public:
    TEST_METHOD(returnsPackedFloat2_128) {
      constexpr std::array expected{1.0, 0.0};
      alignas(YMM_ALIGNMENT) std::array<Float_64, VectorSizes::Y> actual{};
      _mm_store_pd(actual.data(), OneX<PackedFloat2_128>());
      Assert::AreEqual(expected, actual);
    }

    TEST_METHOD(returnsPackedFloat4_128) {
      constexpr std::array expected{1.0f, 0.0f, 0.0f, 0.0f};
      alignas(YMM_ALIGNMENT) std::array<Float_32, VectorSizes::W> actual{};
      _mm_store_ps(actual.data(), OneX<PackedFloat4_128>());
      Assert::AreEqual(expected, actual);
    }

#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    TEST_METHOD(returnsPackedFloat4_256) {
      constexpr std::array expected{1.0, 0.0, 0.0, 0.0};
      alignas(YMM_ALIGNMENT) std::array<Float_64, VectorSizes::W> actual{};
      _mm256_store_pd(actual.data(), OneX<PackedFloat4_256>());
      Assert::AreEqual(expected, actual);
    }

    TEST_METHOD(returnsPackedFloat8_256) {
      constexpr std::array expected{1.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f};
      alignas(YMM_ALIGNMENT) std::array<Float_32, VectorSizes::X8> actual{};
      _mm256_store_ps(actual.data(), OneX<PackedFloat8_256>());
      Assert::AreEqual(expected, actual);
    }
#endif
  };
}
