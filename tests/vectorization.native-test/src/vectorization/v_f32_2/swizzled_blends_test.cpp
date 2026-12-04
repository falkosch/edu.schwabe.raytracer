#include "vectorization_tests.h"

namespace vectorization::test {
  TEST_CLASS(v_f32_2_SwizzledBlendsTest) {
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

    TEST_METHOD(blendsSwizzledVectors) {
      const auto a = withUpper(1.0f, 2.0f, 3.0f, 4.0f);
      const auto b = withUpper(5.0f, 6.0f, 7.0f, 8.0f);
      assertComponents(
          2.0f, 5.0f, swizzledBlend<VectorIndices::Y, VectorIndices::X, false, true>(a, b), 0.0f, L"generic y_x"
      );
      assertComponents(
          6.0f, 6.0f, swizzledBlend<VectorIndices::Y, VectorIndices::Y, true, true>(a, b), 0.0f, L"generic _yy"
      );
      assertComponents(1.0f, 5.0f, x_x(a, b), 0.0f, L"x_x");
      assertComponents(1.0f, 6.0f, x_y(a, b), 0.0f, L"x_y");
      assertComponents(2.0f, 5.0f, y_x(a, b), 0.0f, L"y_x");
      assertComponents(2.0f, 6.0f, y_y(a, b), 0.0f, L"y_y");
    }

    TEST_METHOD(blendsSwizzledVectorsByMask) {
      const auto a = withUpper(1.0f, 2.0f, 3.0f, 4.0f);
      const auto b = withUpper(5.0f, 6.0f, 7.0f, 8.0f);
      assertComponents(
          6.0f, 1.0f, swizzledBlendMasked<VectorIndices::Y, VectorIndices::X>(a, b, v_f32_2(-1.0f, 1.0f)), 0.0f,
          L"float mask"
      );
      const v_f32_2::VectorBoolType mask = v_f32_2(1.0f, 0.0f) > Zero<v_f32_2>();
      assertComponents(
          6.0f, 1.0f, swizzledBlendMasked<VectorIndices::Y, VectorIndices::X>(a, b, mask), 0.0f, L"comparison mask"
      );
    }
  };
}
