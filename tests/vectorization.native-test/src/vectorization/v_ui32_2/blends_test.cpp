#include "vectorization_tests.h"

namespace vectorization::test {
  TEST_CLASS(v_ui32_2_BlendsTest) {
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

    TEST_METHOD(blendsByTemplateArgumentsAndByMask) {
      const auto a = withZW(1, 2, 3, 4);
      const auto b = withZW(5, 6, 7, 8);
      assertComponents(1, 2, blend<false, false>(a, b), L"00");
      assertComponents(1, 6, blend<false, true>(a, b), L"01");
      assertComponents(5, 2, blend<true, false>(a, b), L"10");
      assertComponents(5, 6, blend<true, true>(a, b), L"11");
      assertComponents(
          1, 6, blendMasked(a, b, v_ui32_2(UInt_32{0}, UInt_32{1}) == v_ui32_2(UInt_32{1}, UInt_32{1})), L"comparison"
      );
      assertComponents(
          5, 2,
          blendMasked(a, b, withZW(static_cast<UInt_32>(-1), 0, static_cast<UInt_32>(-1), static_cast<UInt_32>(-1))),
          L"all bits"
      );
    }
  };
}
