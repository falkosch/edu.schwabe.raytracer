#include "vectorization_tests.h"

namespace vectorization::test {
  TEST_CLASS(v_i64_2_ConversionsTest) {
  public:
    TEST_METHOD(convertsToV_f64_2) {
      const auto actual = convert<v_f64_2>(v_i64_2(Int_64{-3}, Int_64{1} << 52));
      Assert::AreEqual(-3.0, x(actual), L"x", LINE_INFO());
      Assert::AreEqual(4503599627370496.0, y(actual), L"y beyond the vector conversions' 2^51", LINE_INFO());
    }
  };
}
