#include "vectorization_tests.h"

namespace vectorization::test {
  TEST_CLASS(v_ui32_3_SwizzledBlendsTest) {
  public:
    static void assertComponents(
        const v_ui32_3::ValueType expectedX, const v_ui32_3::ValueType expectedY, const v_ui32_3::ValueType expectedZ,
        const v_ui32_3 &actual, const wchar_t *message = L"components"
    ) {
      Assert::AreEqual(expectedX, x(actual), message, LINE_INFO());
      Assert::AreEqual(expectedY, y(actual), message, LINE_INFO());
      Assert::AreEqual(expectedZ, z(actual), message, LINE_INFO());
    }

    // x, y and z with the given fourth lane
    static v_ui32_3 withW(const UInt_32 x, const UInt_32 y, const UInt_32 z, const UInt_32 w) {
      return v_ui32_3(v_ui32_4(x, y, z, w).components);
    }

    TEST_METHOD(blendsSwizzledVectorsByTemplateArguments) {
      const auto a = withW(1, 2, 3, 4);
      const auto b = withW(5, 6, 7, 8);
      assertComponents(
          3, 5, 6, swizzledBlend<VectorIndices::Z, VectorIndices::X, VectorIndices::Y, false, true, true>(a, b), L"z_xy"
      );
      assertComponents(
          7, 6, 1, swizzledBlend<VectorIndices::Z, VectorIndices::Y, VectorIndices::X, true, true, false>(a, b), L"zy_x"
      );
    }

    TEST_METHOD(hasNamedSwizzledBlends) {
      const auto a = withW(1, 2, 3, 4);
      const auto b = withW(5, 6, 7, 8);
      assertComponents(1, 1, 5, xx_x(a, b), L"xx_x");
      assertComponents(1, 2, 5, xy_x(a, b), L"xy_x");
      assertComponents(1, 2, 6, xy_y(a, b), L"xy_y");
      assertComponents(2, 3, 5, yz_x(a, b), L"yz_x");
      assertComponents(1, 5, 6, x_xy(a, b), L"x_xy");
      assertComponents(3, 5, 6, z_xy(a, b), L"z_xy");
    }

    TEST_METHOD(blendsSwizzledVectorsByMask) {
      const auto a = withW(1, 2, 3, 4);
      const auto b = withW(5, 6, 7, 8);
      const auto mask = withW(static_cast<UInt_32>(-1), 0, static_cast<UInt_32>(-1), 0);
      assertComponents(
          7, 1, 6, swizzledBlendMasked<VectorIndices::Z, VectorIndices::X, VectorIndices::Y>(a, b, mask), L"masked"
      );
    }
  };
}
