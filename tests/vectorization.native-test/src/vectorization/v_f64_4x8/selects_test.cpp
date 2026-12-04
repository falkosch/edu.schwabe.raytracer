#include "vectorization_tests.h"

namespace vectorization::test {
  TEST_CLASS(v_f64_4x8_SelectsTest) {
  public:
    TEST_METHOD(selectTakesEachLanesVectorByTheMask) {
      // true in the lanes 1, 2, 5 and 6
      const auto mask = v_f64_8(0.0, 1.0, 2.0, 0.0, 0.0, 1.0, 2.0, 0.0) > Zero<v_f64_8>();
      const auto onTrue = v_f64_4(1.0, 2.0, 3.0, 4.0);
      const auto onFalse = v_f64_4(-1.0, -2.0, -3.0, -4.0);
      v_f64_4 stored[v_f64_4x8::SIZE_SOA];
      store(select(mask, v_f64_4x8(onTrue), v_f64_4x8(onFalse)), stored);
      for (ASizeT lane = 0; lane < v_f64_4x8::SIZE_SOA; ++lane) {
        const auto &expected = lane % 4 == 1 || lane % 4 == 2 ? onTrue : onFalse;
        for (ASizeT i = 0; i < v_f64_4::SIZE; ++i) {
          Assert::AreEqual(expected[i], stored[lane][i], L"component mismatch", LINE_INFO());
        }
      }
    }
  };
}
