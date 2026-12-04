#include "vectorization_tests.h"

namespace vectorization::test {
  TEST_CLASS(v_i64_8_SwizzledBlendsTest) {
  public:
    TEST_METHOD(swizzlesTheSecondVectorAndBlends) {
      const v_i64_8 a(Int_64{1}, Int_64{2}, Int_64{3}, Int_64{4}, Int_64{5}, Int_64{6}, Int_64{7}, Int_64{8});
      const auto b = -a;
      const auto actual = swizzledBlend<3, 0, 1, 2, true, false, true, false, false, true, true, false>(a, b);
      const v_i64_8 expected(
          Int_64{-4}, Int_64{2}, Int_64{-2}, Int_64{4}, Int_64{5}, Int_64{-5}, Int_64{-6}, Int_64{8}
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
