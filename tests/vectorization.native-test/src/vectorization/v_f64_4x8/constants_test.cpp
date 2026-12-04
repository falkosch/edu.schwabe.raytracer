#include "vectorization_tests.h"

namespace vectorization::test {
  TEST_CLASS(v_f64_4x8_ConstantsTest) {
  public:
    TEST_METHOD(zeroIsZeroInEveryLane) {
      const auto zero = Zero<v_f64_4x8>();
      Assert::IsTrue(allTrue(zero.soaX == Zero<v_f64_8>()), L"soaX", LINE_INFO());
      Assert::IsTrue(allTrue(zero.soaY == Zero<v_f64_8>()), L"soaY", LINE_INFO());
      Assert::IsTrue(allTrue(zero.soaZ == Zero<v_f64_8>()), L"soaZ", LINE_INFO());
      Assert::IsTrue(allTrue(zero.soaW == Zero<v_f64_8>()), L"soaW", LINE_INFO());
    }
  };
}
