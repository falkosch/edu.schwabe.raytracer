#include "vectorization_tests.h"

namespace vectorization::test {
  TEST_CLASS(v_f32_3x4_ConstantsTest) {
  public:
    TEST_METHOD(zeroIsZeroInEveryLane) {
      const auto zero = Zero<v_f32_3x4>();
      Assert::IsTrue(allTrue(zero.soaX == Zero<v_f32_4>()), L"soaX", LINE_INFO());
      Assert::IsTrue(allTrue(zero.soaY == Zero<v_f32_4>()), L"soaY", LINE_INFO());
      Assert::IsTrue(allTrue(zero.soaZ == Zero<v_f32_4>()), L"soaZ", LINE_INFO());
    }
  };
}
