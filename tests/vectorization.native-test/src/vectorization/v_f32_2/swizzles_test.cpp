#include "vectorization_tests.h"

namespace vectorization::test {
  TEST_CLASS(v_f32_2_SwizzlesTest) {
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

    TEST_METHOD(swizzles) {
      const auto given = withNaNAbove(1.0f, 2.0f);
      assertComponents(1.0f, 2.0f, swizzle<VectorIndices::X, VectorIndices::Y>(given), 0.0f, L"generic xy");
      assertComponents(2.0f, 1.0f, swizzle<VectorIndices::Y, VectorIndices::X>(given), 0.0f, L"generic yx");
      assertComponents(1.0f, 1.0f, xx(given), 0.0f, L"xx");
      assertComponents(2.0f, 1.0f, yx(given), 0.0f, L"yx");
      assertComponents(2.0f, 2.0f, yy(given), 0.0f, L"yy");
    }
  };
}
