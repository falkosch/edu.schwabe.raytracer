#include "vectorization_tests.h"

namespace vectorization::test {
  TEST_CLASS(v_ui32_3_SwizzlesTest) {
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

    TEST_METHOD(swizzlesByTemplateArguments) {
      const auto given = withW(1, 2, 3, 4);
      assertComponents(3, 1, 2, swizzle<VectorIndices::Z, VectorIndices::X, VectorIndices::Y>(given), L"zxy");
      assertComponents(1, 2, 3, swizzle<VectorIndices::X, VectorIndices::Y, VectorIndices::Z>(given), L"xyz");
    }

    TEST_METHOD(hasNamedSwizzles) {
      const auto given = withW(1, 2, 3, 4);
      assertComponents(1, 1, 1, xxx(given), L"xxx");
      assertComponents(1, 1, 2, xxy(given), L"xxy");
      assertComponents(1, 1, 3, xxz(given), L"xxz");
      assertComponents(1, 2, 1, xyx(given), L"xyx");
      assertComponents(1, 2, 2, xyy(given), L"xyy");
      assertComponents(1, 3, 1, xzx(given), L"xzx");
      assertComponents(1, 3, 2, xzy(given), L"xzy");
      assertComponents(1, 3, 3, xzz(given), L"xzz");
      assertComponents(2, 1, 1, yxx(given), L"yxx");
      assertComponents(2, 1, 2, yxy(given), L"yxy");
      assertComponents(2, 1, 3, yxz(given), L"yxz");
      assertComponents(2, 2, 1, yyx(given), L"yyx");
      assertComponents(2, 2, 2, yyy(given), L"yyy");
      assertComponents(2, 2, 3, yyz(given), L"yyz");
      assertComponents(2, 3, 1, yzx(given), L"yzx");
      assertComponents(2, 3, 2, yzy(given), L"yzy");
      assertComponents(2, 3, 3, yzz(given), L"yzz");
      assertComponents(3, 1, 1, zxx(given), L"zxx");
      assertComponents(3, 1, 2, zxy(given), L"zxy");
      assertComponents(3, 1, 3, zxz(given), L"zxz");
      assertComponents(3, 2, 1, zyx(given), L"zyx");
      assertComponents(3, 2, 2, zyy(given), L"zyy");
      assertComponents(3, 2, 3, zyz(given), L"zyz");
      assertComponents(3, 3, 1, zzx(given), L"zzx");
      assertComponents(3, 3, 2, zzy(given), L"zzy");
      assertComponents(3, 3, 3, zzz(given), L"zzz");
    }
  };
}
