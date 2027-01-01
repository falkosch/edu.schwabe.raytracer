#include "vectorization_tests.h"

// (the constants' own builder, which the barrel header doesn't hand out)
#include <vectorization/constants/packed_constant.h>

#include <array>

namespace vectorization::test {
  TEST_CLASS(PackedConstantTest) {
  public:
    TEST_METHOD(setsLanesOf16BitsByTheirFlags128) {
      constexpr std::array<Int_16, 8> expected{0, 7, 7, 7, 0, 0, 0, 0};
      alignas(XMM_ALIGNMENT) std::array<Int_16, 8> actual{};
      _mm_store_si128(
          reinterpret_cast<__m128i *>(actual.data()),
          (packedConstant<PackedInts_128, Int_16{7}, false, true, true, true, false, false, false, false>())
      );
      Assert::IsTrue(expected == actual);
    }

#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
    // lanes narrower than 32 bits, each by its own flag (neighbours within a half): two lanes of a word that differ
    TEST_METHOD(setsLanesOf16BitsByTheirFlags256) {
      constexpr std::array<Int_16, 16> expected{0, 7, 7, 7, 0, 0, 0, 0, 0, 0, 0, 0, 0, 7, 7, 0};
      alignas(YMM_ALIGNMENT) std::array<Int_16, 16> actual{};
      _mm256_store_si256(
          reinterpret_cast<__m256i *>(actual.data()),
          (packedConstant<
              PackedInts_256, Int_16{7}, false, true, true, true, false, false, false, false, false, false, false, false,
              false, true, true, false
          >())
      );
      Assert::IsTrue(expected == actual);
    }

    TEST_METHOD(setsLanesOf32BitsByTheirFlags256) {
      constexpr std::array<Int_32, 8> expected{0, 7, 7, 0, 7, 7, 0, 0};
      alignas(YMM_ALIGNMENT) std::array<Int_32, 8> actual{};
      _mm256_store_si256(
          reinterpret_cast<__m256i *>(actual.data()),
          (packedConstant<PackedInts_256, Int_32{7}, false, true, true, false, true, true, false, false>())
      );
      Assert::IsTrue(expected == actual);
    }
#endif
  };
}
