#include "vectorization_tests.h"

namespace vectorization::test {
  TEST_CLASS(v_f64_8_SwizzledBlendsTest) {
  public:
    TEST_METHOD(swizzlesTheSecondVectorAndBlends) {
      const v_f64_8 a(
          Float_64{1}, Float_64{2}, Float_64{3}, Float_64{4}, Float_64{5}, Float_64{6}, Float_64{7}, Float_64{8}
      );
      const auto b = -a;
      const auto actual = swizzledBlend<3, 0, 1, 2, true, false, true, false, false, true, true, false>(a, b);
      const v_f64_8 expected(
          Float_64{-4}, Float_64{2}, Float_64{-2}, Float_64{4}, Float_64{5}, Float_64{-5}, Float_64{-6}, Float_64{8}
      );
      assertLanes(
          [&](const ASizeT i) {
            return expected[i];
          },
          actual, L"swizzledBlend", LINE_INFO()
      );
    }
  };
}
