#include "vectorization_tests.h"

namespace vectorization::test {
  TEST_CLASS(v_f32_2_ConversionsTest) {
  public:
    static constexpr Float_32 Tolerance = 1e-5f;

    static void assertComponents(
        const Float_32 expectedX, const Float_32 expectedY, const v_f32_2 &actual, const Float_32 tolerance = 0.0f,
        const wchar_t *message = L"components"
    ) {
      Assert::AreEqual(expectedX, x(actual), tolerance, message, LINE_INFO());
      Assert::AreEqual(expectedY, y(actual), tolerance, message, LINE_INFO());
    }

    // x and y with the given upper lanes of the register, which no function may let into a result
    static v_f32_2 withUpper(const Float_32 x, const Float_32 y, const Float_32 z, const Float_32 w) {
      return v_f32_2(_mm_set_ps(w, z, y, x));
    }

    static v_f32_2 withNaNAbove(const Float_32 x, const Float_32 y) {
      return withUpper(x, y, NotANumber<Float_32>(), NotANumber<Float_32>());
    }

    TEST_METHOD(convertsFromThreeAndFourComponents) {
      assertComponents(1.0f, 2.0f, convert<v_f32_2>(v_f32_4(1.0f, 2.0f, 3.0f, 4.0f)), 0.0f, L"from v_f32_4");
      assertComponents(1.0f, 2.0f, convert<v_f32_2>(v_f32_3(1.0f, 2.0f, 3.0f)), 0.0f, L"from v_f32_3");
      assertComponents(1.0f, 2.0f, convert<v_f32_2>(withNaNAbove(1.0f, 2.0f)), 0.0f, L"itself");
    }

    TEST_METHOD(convertsToThreeAndFourComponentsWithZeros) {
      const auto given = withNaNAbove(1.0f, 2.0f);
      Assert::IsTrue(allTrue(v_f32_4(1.0f, 2.0f, 0.0f, 0.0f) == convert<v_f32_4>(given)), L"to v_f32_4", LINE_INFO());
      Assert::IsTrue(allTrue(v_f32_3(1.0f, 2.0f, 0.0f) == convert<v_f32_3>(given)), L"to v_f32_3", LINE_INFO());
      assertComponents(1.0f, 2.0f, convert<v_f32_2>(convert<v_f32_4>(given)), 0.0f, L"round trip");
    }

    TEST_METHOD(convertsFromTwoUnsigned64BitIntegers) {
      assertComponents(3.0f, 5.0f, convert<v_f32_2>(v_ui64_2(UInt_64{3}, UInt_64{5})), 0.0f, L"sizes");
    }
  };
}
