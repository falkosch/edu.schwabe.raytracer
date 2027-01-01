#include "vectorization_tests.h"

namespace vectorization::test {
  TEST_CLASS(v_ui64_8_SwizzledBlendsTest) {
  public:
    TEST_METHOD(swizzlesBothVectorsAndBlends) {
      const v_ui64_8 a(UInt_64{1}, UInt_64{2}, UInt_64{3}, UInt_64{4}, UInt_64{5}, UInt_64{6}, UInt_64{7}, UInt_64{8});
      const auto b = a * v_ui64_8(UInt_64{10});
      const auto actual = swizzledBlend<3, 0, 1, 2, true, false, true, false, false, true, true, false>(a, b);
      const v_ui64_8 expected(
          UInt_64{40}, UInt_64{1}, UInt_64{20}, UInt_64{3}, UInt_64{8}, UInt_64{50}, UInt_64{60}, UInt_64{7}
      );
      assertLanes(
          [&](const ASizeT i) {
            return expected[i];
          },
          actual, L"swizzledBlend", LINE_INFO()
      );
    }

    TEST_METHOD(swizzlesBothVectorsAndBlendsByAMask) {
      const v_ui64_8 a(UInt_64{1}, UInt_64{2}, UInt_64{3}, UInt_64{4}, UInt_64{5}, UInt_64{6}, UInt_64{7}, UInt_64{8});
      const v_ui64_8 b(UInt_64{11}, UInt_64{12}, UInt_64{13}, UInt_64{14}, UInt_64{15}, UInt_64{16}, UInt_64{17}, UInt_64{18});
      const auto set = ~UInt_64{0};
      const v_ui64_8 mask(set, UInt_64{0}, set, UInt_64{0}, UInt_64{0}, set, set, UInt_64{0});
      const auto actual = swizzledBlendMasked<3, 0, 1, 2>(a, b, mask);
      const v_ui64_8 expected(UInt_64{14}, UInt_64{1}, UInt_64{12}, UInt_64{3}, UInt_64{8}, UInt_64{15}, UInt_64{16}, UInt_64{7});
      assertLanes(
          [&](const ASizeT i) {
            return expected[i];
          },
          actual, L"swizzledBlendMasked", LINE_INFO()
      );
      assertLanes(
          [&](const ASizeT i) {
            return a[i];
          },
          swizzledBlendMasked<0, 1, 2, 3>(a, b, Zero<v_ui64_8>()), L"no lane set", LINE_INFO()
      );
    }
  };
}
