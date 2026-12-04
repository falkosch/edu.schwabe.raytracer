#include "vectorization_tests.h"

namespace vectorization::test {
  TEST_CLASS(v_f64_4x4_FunctionsTest) {
  public:
    TEST_METHOD(transposeConvertsSoaLayoutToAosRows) {
      const v_f64_4x4 given{
          v_f64_4{1.0, 5.0, 9.0, 13.0},  // soaX
          v_f64_4{2.0, 6.0, 10.0, 14.0}, // soaY
          v_f64_4{3.0, 7.0, 11.0, 15.0}, // soaZ
          v_f64_4{4.0, 8.0, 12.0, 16.0}  // soaW
      };

      const auto actual = transpose(given);

      Assert::IsTrue(allTrue(actual.soaX == v_f64_4{1.0, 2.0, 3.0, 4.0}), L"soaX mismatch", LINE_INFO());
      Assert::IsTrue(allTrue(actual.soaY == v_f64_4{5.0, 6.0, 7.0, 8.0}), L"soaY mismatch", LINE_INFO());
      Assert::IsTrue(allTrue(actual.soaZ == v_f64_4{9.0, 10.0, 11.0, 12.0}), L"soaZ mismatch", LINE_INFO());
      Assert::IsTrue(allTrue(actual.soaW == v_f64_4{13.0, 14.0, 15.0, 16.0}), L"soaW mismatch", LINE_INFO());
    }

    TEST_METHOD(transposeOfTransposeReturnsOriginal) {
      const v_f64_4x4 given{
          v_f64_4{1.0, 5.0, 9.0, 13.0}, v_f64_4{2.0, 6.0, 10.0, 14.0}, v_f64_4{3.0, 7.0, 11.0, 15.0},
          v_f64_4{4.0, 8.0, 12.0, 16.0}
      };

      const auto actual = transpose(transpose(given));

      Assert::IsTrue(allTrue(actual.soaX == given.soaX), L"soaX mismatch", LINE_INFO());
      Assert::IsTrue(allTrue(actual.soaY == given.soaY), L"soaY mismatch", LINE_INFO());
      Assert::IsTrue(allTrue(actual.soaZ == given.soaZ), L"soaZ mismatch", LINE_INFO());
      Assert::IsTrue(allTrue(actual.soaW == given.soaW), L"soaW mismatch", LINE_INFO());
    }
  };
}
