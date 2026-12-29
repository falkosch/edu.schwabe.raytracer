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

    TEST_METHOD(roundsEightFloatsToUnsignedIntegers) {
      const v_f64_8 values(0., 1., 2.5, 3.4, 1000., 65535.6, 8388609., 2147483520.);
      const auto fromFloats = convert<v_ui32_8>(opaque(convert<v_f32_8>(values)));
      const auto fromDoubles = convert<v_ui32_8>(opaque(values));
      constexpr UInt_32 Expected[]{0u, 1u, 2u, 3u, 1000u, 65536u, 8388609u, 2147483520u};
      for (ASizeT lane = 0; lane < 8; ++lane) {
        Assert::AreEqual(Expected[lane], fromFloats[lane], L"of v_f32_8", LINE_INFO());
        Assert::AreEqual(Expected[lane], fromDoubles[lane], L"of v_f64_8", LINE_INFO());
      }
    }
  };
}
