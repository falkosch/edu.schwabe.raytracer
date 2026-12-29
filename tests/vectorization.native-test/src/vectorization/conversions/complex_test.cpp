#include "vectorization_tests.h"

namespace vectorization::test {
  TEST_CLASS(ComplexConversionsTest) {
  public:
    TEST_METHOD(convertsFloatsToTheWholeUnsigned64BitRange) {
      const auto fromFloats = convert<v_ui64_2>(opaque(v_f32_4(1.5e19f, 2.7f, 0.0f, 0.0f)));
      Assert::IsTrue(convert<UInt_64>(1.5e19f) == x(fromFloats), L"x of v_f32_4", LINE_INFO());
      Assert::IsTrue(UInt_64{3} == y(fromFloats), L"y of v_f32_4", LINE_INFO());

      const auto fromDoubles = convert<v_ui64_2>(opaque(v_f64_4(2.5, 1.5e19, 0.0, 0.0)));
      Assert::IsTrue(UInt_64{2} == x(fromDoubles), L"x of v_f64_4", LINE_INFO());
      Assert::IsTrue(UInt_64{15000000000000000000u} == y(fromDoubles), L"y of v_f64_4", LINE_INFO());
    }

    TEST_METHOD(wrapsNegativeIntegersAroundAsTheScalarConversion) {
      const auto actual = convert<v_ui64_2>(v_i32_4(-1, 7, 0, 0));
      Assert::IsTrue(convert<UInt_64>(Int_32{-1}) == x(actual), L"-1", LINE_INFO());
      Assert::IsTrue(UInt_64{7} == y(actual), L"7", LINE_INFO());
    }
  };
}
