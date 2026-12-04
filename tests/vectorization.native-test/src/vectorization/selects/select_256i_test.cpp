#include "vectorization_tests.h"

namespace vectorization::test {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
  TEST_CLASS(Select256iTest) {
  public:
    TEST_METHOD(selectsOneOfTwoPackedInts_128WithBoolConditionMask) {
      const auto givenTruthy = _mm256_set1_epi32(1);
      const auto givenFalsy = _mm256_set1_epi32(2);

      {
        const auto actual = select(true, givenTruthy, givenFalsy);
        const auto matchExpected = compareEqual32(givenTruthy, actual);
        Assert::AreEqual(
            1, _mm256_testc_si256(matchExpected, MaskAll<PackedInts_256>()), L"select value mismatch", LINE_INFO()
        );
      }

      {
        const auto actual = select(false, givenTruthy, givenFalsy);
        const auto matchExpected = compareEqual32(givenFalsy, actual);
        Assert::AreEqual(
            1, _mm256_testc_si256(matchExpected, MaskAll<PackedInts_256>()), L"select value mismatch", LINE_INFO()
        );
      }
    }
  };
#endif
}
