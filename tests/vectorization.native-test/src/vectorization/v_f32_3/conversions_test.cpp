#include "vectorization_tests.h"

namespace vectorization::test {
  TEST_CLASS(v_f32_3_ConversionsTest) {
  public:
    TEST_METHOD(convertsFromFourComponentsDroppingW) {
      const v_f32_4 given{1.0f, 2.0f, 3.0f, 4.0f};
      const auto actual = convert<v_f32_3>(given);
      Assert::IsTrue(std::is_same_v<const v_f32_3, decltype(actual)>, L"Result type mismatch", LINE_INFO());
      Assert::AreEqual(1.0f, x(actual), L"X mismatch", LINE_INFO());
      Assert::AreEqual(2.0f, y(actual), L"Y mismatch", LINE_INFO());
      Assert::AreEqual(3.0f, z(actual), L"Z mismatch", LINE_INFO());
    }

    TEST_METHOD(convertsToFourComponentsWithZeroW) {
      // whatever the fourth lane holds, w becomes 0
      const v_f32_3 given{_mm_set_ps(NotANumber<Float_32>(), 3.0f, 2.0f, 1.0f)};
      const auto actual = convert<v_f32_4>(given);
      Assert::IsTrue(std::is_same_v<const v_f32_4, decltype(actual)>, L"Result type mismatch", LINE_INFO());
      Assert::AreEqual(1.0f, x(actual), L"X mismatch", LINE_INFO());
      Assert::AreEqual(2.0f, y(actual), L"Y mismatch", LINE_INFO());
      Assert::AreEqual(3.0f, z(actual), L"Z mismatch", LINE_INFO());
      Assert::AreEqual(0.0f, w(actual), L"W mismatch", LINE_INFO());
    }

    TEST_METHOD(convertsToFourComponentsWithGivenW) {
      const v_f32_3 given{_mm_set_ps(NotANumber<Float_32>(), 3.0f, 2.0f, 1.0f)};
      const auto actual = convert<v_f32_4>(given, 1.0f);
      Assert::AreEqual(1.0f, x(actual), L"X mismatch", LINE_INFO());
      Assert::AreEqual(2.0f, y(actual), L"Y mismatch", LINE_INFO());
      Assert::AreEqual(3.0f, z(actual), L"Z mismatch", LINE_INFO());
      Assert::AreEqual(1.0f, w(actual), L"W mismatch", LINE_INFO());
    }

    TEST_METHOD(convertsToItself) {
      const v_f32_3 given{1.0f, 2.0f, 3.0f};
      const auto actual = convert<v_f32_3>(given);
      Assert::IsTrue(allTrue3(given == actual));
    }

    TEST_METHOD(roundTripsThroughFourComponents) {
      const v_f32_3 given{1.0f, 2.0f, 3.0f};
      const auto actual = convert<v_f32_3>(convert<v_f32_4>(given, 5.0f));
      Assert::IsTrue(allTrue3(given == actual));
    }

    TEST_METHOD(apiAliasIsTheThreeComponentType) {
#ifndef VECTORIZATION_HIGH_PRECISION
      Assert::IsTrue(std::is_same_v<v_f32_3, Float3>, L"Float3 is not v_f32_3", LINE_INFO());
#endif
      Assert::IsTrue(std::is_same_v<v_f32_3, Float3_32>, L"Float3_32 is not v_f32_3", LINE_INFO());
    }
  };
}
