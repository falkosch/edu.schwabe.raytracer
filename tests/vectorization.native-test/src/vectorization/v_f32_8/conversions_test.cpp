#include "vectorization_tests.h"

namespace vectorization::test {
  TEST_CLASS(v_f32_8_ConversionsTest) {
  public:
    TEST_METHOD(float8AliasMatchesType) {
      Assert::IsTrue(std::is_same_v<Float8_32, v_f32_8>, L"Float8_32 alias", LINE_INFO());
#ifndef VECTORIZATION_HIGH_PRECISION
      Assert::IsTrue(std::is_same_v<Float8, v_f32_8>, L"Float8 alias", LINE_INFO());
#endif
    }

    TEST_METHOD(roundsToTheNearestInteger) {
      const v_f32_8 given(0.5f, 1.5f, -0.5f, -2.5f, 2.75f, -2.75f, 16777216.0f, -2147483648.0f);
      const std::array<Int_32, 8> expected{0, 2, 0, -2, 3, -3, 16777216, std::numeric_limits<Int_32>::min()};
      assertLanes(
          [&](const ASizeT i) {
            return expected[i];
          },
          convert<v_i32_8>(given), L"v_i32_8", LINE_INFO()
      );
    }
  };
}
