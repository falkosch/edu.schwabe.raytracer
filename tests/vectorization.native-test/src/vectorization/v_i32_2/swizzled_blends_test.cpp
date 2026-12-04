#include "vectorization_tests.h"

namespace vectorization::test {
  TEST_CLASS(v_i32_2_SwizzledBlendsTest) {
  public:
    static void assertComponents(
        const v_i32_2::ValueType expectedX, const v_i32_2::ValueType expectedY, const v_i32_2 &actual,
        const wchar_t *message = L"components"
    ) {
      Assert::AreEqual(expectedX, x(actual), message, LINE_INFO());
      Assert::AreEqual(expectedY, y(actual), message, LINE_INFO());
    }

    // x and y with the given upper lanes
    static v_i32_2 withZW(const Int_32 x, const Int_32 y, const Int_32 z, const Int_32 w) {
      return v_i32_2(v_i32_4(x, y, z, w).components);
    }

    TEST_METHOD(blendsSwizzledVectors) {
      const auto a = withZW(1, 2, 3, 4);
      const auto b = withZW(5, 6, 7, 8);
      assertComponents(2, 5, swizzledBlend<VectorIndices::Y, VectorIndices::X, false, true>(a, b), L"generic y_x");
      assertComponents(6, 6, swizzledBlend<VectorIndices::Y, VectorIndices::Y, true, true>(a, b), L"generic _yy");
      assertComponents(1, 5, x_x(a, b), L"x_x");
      assertComponents(1, 6, x_y(a, b), L"x_y");
      assertComponents(2, 5, y_x(a, b), L"y_x");
      assertComponents(2, 6, y_y(a, b), L"y_y");
      assertComponents(
          6, 1, swizzledBlendMasked<VectorIndices::Y, VectorIndices::X>(a, b, withZW(-1, 0, 0, -1)), L"masked"
      );
    }
  };
}
