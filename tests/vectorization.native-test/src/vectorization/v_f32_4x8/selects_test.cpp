#include "vectorization_tests.h"

namespace vectorization::test {
  TEST_CLASS(v_f32_4x8_SelectsTest) {
  public:
    TEST_METHOD(selectTakesEachLanesVectorByTheMask) {
      // true in the lanes 1, 2, 5 and 6
      const auto mask = v_f32_8(0.0f, 1.0f, 2.0f, 0.0f, 0.0f, 1.0f, 2.0f, 0.0f) > Zero<v_f32_8>();
      const auto onTrue = v_f32_4(1.0f, 2.0f, 3.0f, 4.0f);
      const auto onFalse = v_f32_4(-1.0f, -2.0f, -3.0f, -4.0f);
      v_f32_4 stored[v_f32_4x8::SIZE_SOA];
      store(select(mask, v_f32_4x8(onTrue), v_f32_4x8(onFalse)), stored);
      for (ASizeT lane = 0; lane < v_f32_4x8::SIZE_SOA; ++lane) {
        const auto &expected = lane % 4 == 1 || lane % 4 == 2 ? onTrue : onFalse;
        for (ASizeT i = 0; i < v_f32_4::SIZE; ++i) {
          Assert::AreEqual(expected[i], stored[lane][i], L"component mismatch", LINE_INFO());
        }
      }
    }
  };
}
