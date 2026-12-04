#include "vectorization_tests.h"

namespace vectorization::test {
  TEST_CLASS(v_ui32_2_SwizzledBlendsTest) {
  public:
    static void assertComponents(
        const v_ui32_2::ValueType expectedX, const v_ui32_2::ValueType expectedY, const v_ui32_2 &actual,
        const wchar_t *message = L"components"
    ) {
      Assert::AreEqual(expectedX, x(actual), message, LINE_INFO());
      Assert::AreEqual(expectedY, y(actual), message, LINE_INFO());
    }

    // x and y with the given upper lanes
    static v_ui32_2 withZW(const UInt_32 x, const UInt_32 y, const UInt_32 z, const UInt_32 w) {
      return v_ui32_2(v_ui32_4(x, y, z, w).components);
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
          6, 1,
          swizzledBlendMasked<VectorIndices::Y, VectorIndices::X>(
              a, b, withZW(static_cast<UInt_32>(-1), 0, 0, static_cast<UInt_32>(-1))
          ),
          L"masked"
      );
    }
  };
}
