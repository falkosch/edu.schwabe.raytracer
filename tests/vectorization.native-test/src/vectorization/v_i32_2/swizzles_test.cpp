#include "vectorization_tests.h"

namespace vectorization::test {
  TEST_CLASS(v_i32_2_SwizzlesTest) {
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

    TEST_METHOD(swizzles) {
      const auto given = withZW(1, 2, 3, 4);
      assertComponents(2, 1, swizzle<VectorIndices::Y, VectorIndices::X>(given), L"generic yx");
      assertComponents(1, 2, swizzle<VectorIndices::X, VectorIndices::Y>(given), L"generic xy");
      assertComponents(1, 1, xx(given), L"xx");
      assertComponents(2, 1, yx(given), L"yx");
      assertComponents(2, 2, yy(given), L"yy");
    }
  };
}
