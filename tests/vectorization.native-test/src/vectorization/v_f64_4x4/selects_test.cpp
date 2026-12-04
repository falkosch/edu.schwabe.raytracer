#include "vectorization_tests.h"

namespace vectorization::test {
  TEST_CLASS(v_f64_4x4_SelectsTest) {
  public:
    TEST_METHOD(selectTakesEachLanesVectorByTheMask) {
      // true in the lanes 1 and 2 of every four
      const auto mask = v_f64_4(0.0, 1.0, 2.0, 0.0) > Zero<v_f64_4>();
      const auto onTrue = v_f64_4(1.0, 2.0, 3.0, 4.0);
      const auto onFalse = v_f64_4(-1.0, -2.0, -3.0, -4.0);
      v_f64_4 stored[v_f64_4x4::SIZE_SOA];
      store(select(mask, v_f64_4x4(onTrue), v_f64_4x4(onFalse)), stored);
      for (ASizeT lane = 0; lane < v_f64_4x4::SIZE_SOA; ++lane) {
        const auto &expected = lane % 4 == 1 || lane % 4 == 2 ? onTrue : onFalse;
        for (ASizeT i = 0; i < v_f64_4::SIZE; ++i) {
          Assert::AreEqual(expected[i], stored[lane][i], L"component mismatch", LINE_INFO());
        }
      }
    }
  };
}
