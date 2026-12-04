#include "vectorization_tests.h"

namespace vectorization::test {
  TEST_CLASS(v_f32_2_SelectsTest) {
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

    TEST_METHOD(selectsByBoolComparisonAndFloatMask) {
      const v_f32_2 onTrue{1.0f, 2.0f};
      const v_f32_2 onFalse{5.0f, 6.0f};
      assertComponents(1.0f, 2.0f, select(true, onTrue, onFalse), 0.0f, L"true");
      assertComponents(5.0f, 6.0f, select(false, onTrue, onFalse), 0.0f, L"false");
      const v_f32_2::VectorBoolType mask = onTrue < v_f32_2(1.5f);
      assertComponents(1.0f, 6.0f, select(mask, onTrue, onFalse), 0.0f, L"comparison mask");
      // a lane that is 0 is false, any other true
      assertComponents(5.0f, 2.0f, select(v_f32_2(0.0f, -1.0f), onTrue, onFalse), 0.0f, L"float mask");
      assertComponents(
          1.0f, 6.0f, select(v_f32_2(1.0f, NegativeZero<Float_32>()), onTrue, onFalse), 0.0f, L"-0 is false"
      );
    }
  };
}
