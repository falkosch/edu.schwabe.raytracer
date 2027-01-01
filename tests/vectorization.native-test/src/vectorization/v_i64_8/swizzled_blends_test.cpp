#include "vectorization_tests.h"

namespace vectorization::test {
  TEST_CLASS(v_i64_8_SwizzledBlendsTest) {
  public:
    TEST_METHOD(swizzlesBothVectorsAndBlends) {
      const v_i64_8 a(Int_64{1}, Int_64{2}, Int_64{3}, Int_64{4}, Int_64{5}, Int_64{6}, Int_64{7}, Int_64{8});
      const auto b = -a;
      const auto actual = swizzledBlend<3, 0, 1, 2, true, false, true, false, false, true, true, false>(a, b);
      const v_i64_8 expected(
          Int_64{-4}, Int_64{1}, Int_64{-2}, Int_64{3}, Int_64{8}, Int_64{-5}, Int_64{-6}, Int_64{7}
      );
      assertLanes(
          [&](const ASizeT i) {
            return expected[i];
          },
          actual, L"swizzledBlend", LINE_INFO()
      );
    }

    TEST_METHOD(swizzlesBothVectorsAndBlendsByAMask) {
      const v_i64_8 a(Int_64{1}, Int_64{2}, Int_64{3}, Int_64{4}, Int_64{5}, Int_64{6}, Int_64{7}, Int_64{8});
      const v_i64_8 b(Int_64{11}, Int_64{12}, Int_64{13}, Int_64{14}, Int_64{15}, Int_64{16}, Int_64{17}, Int_64{18});
      const auto set = ~Int_64{0};
      const v_i64_8 mask(set, Int_64{0}, set, Int_64{0}, Int_64{0}, set, set, Int_64{0});
      const auto actual = swizzledBlendMasked<3, 0, 1, 2>(a, b, mask);
      const v_i64_8 expected(Int_64{14}, Int_64{1}, Int_64{12}, Int_64{3}, Int_64{8}, Int_64{15}, Int_64{16}, Int_64{7});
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
          swizzledBlendMasked<0, 1, 2, 3>(a, b, Zero<v_i64_8>()), L"no lane set", LINE_INFO()
      );
    }
  };
}
