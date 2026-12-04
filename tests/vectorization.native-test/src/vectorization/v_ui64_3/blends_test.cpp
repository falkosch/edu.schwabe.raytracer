#include "vectorization_tests.h"

namespace vectorization::test {
  TEST_CLASS(v_ui64_3_BlendsTest) {
  public:
    static void assertComponents(
        const v_ui64_3::ValueType expectedX, const v_ui64_3::ValueType expectedY, const v_ui64_3::ValueType expectedZ,
        const v_ui64_3 &actual, const wchar_t *message = L"components"
    ) {
      Assert::AreEqual(expectedX, x(actual), message, LINE_INFO());
      Assert::AreEqual(expectedY, y(actual), message, LINE_INFO());
      Assert::AreEqual(expectedZ, z(actual), message, LINE_INFO());
    }

    // x, y and z with the given fourth lane
    static v_ui64_3 withW(const UInt_64 x, const UInt_64 y, const UInt_64 z, const UInt_64 w) {
      return v_ui64_3(v_ui64_4(x, y, z, w).components);
    }

    TEST_METHOD(blendsByTemplateArguments) {
      const auto a = withW(1, 2, 3, 4);
      const auto b = withW(5, 6, 7, 8);
      assertComponents(1, 2, 3, blend<false, false, false>(a, b), L"000");
      assertComponents(1, 2, 7, blend<false, false, true>(a, b), L"001");
      assertComponents(1, 6, 3, blend<false, true, false>(a, b), L"010");
      assertComponents(1, 6, 7, blend<false, true, true>(a, b), L"011");
      assertComponents(5, 2, 3, blend<true, false, false>(a, b), L"100");
      assertComponents(5, 2, 7, blend<true, false, true>(a, b), L"101");
      assertComponents(5, 6, 3, blend<true, true, false>(a, b), L"110");
      assertComponents(5, 6, 7, blend<true, true, true>(a, b), L"111");
      assertComponents(1, 6, 7, x_yz(a, b), L"x_yz");
    }

    TEST_METHOD(blendsByMask) {
      const auto a = v_ui64_3(UInt_64{1}, UInt_64{2}, UInt_64{3});
      const auto b = v_ui64_3(UInt_64{5}, UInt_64{6}, UInt_64{7});
      assertComponents(
          1, 6, 3,
          blendMasked(
              a, b, v_ui64_3(UInt_64{0}, UInt_64{1}, UInt_64{2}) == v_ui64_3(UInt_64{1}, UInt_64{1}, UInt_64{1})
          ),
          L"comparison"
      );
      assertComponents(
          5, 2, 7, blendMasked(a, b, withW(static_cast<UInt_64>(-1), 0, static_cast<UInt_64>(-1), 0)), L"all bits"
      );
      assertComponents(1, 2, 3, blendMasked(a, b, withW(0, 0, 0, static_cast<UInt_64>(-1))), L"the fourth lane");
    }
  };
}
