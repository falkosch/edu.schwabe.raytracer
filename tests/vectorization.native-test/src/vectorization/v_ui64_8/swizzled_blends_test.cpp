#include "vectorization_tests.h"

namespace vectorization::test {
  TEST_CLASS(v_ui64_8_SwizzledBlendsTest) {
  public:
    TEST_METHOD(swizzlesTheSecondVectorAndBlends) {
      const v_ui64_8 a(UInt_64{1}, UInt_64{2}, UInt_64{3}, UInt_64{4}, UInt_64{5}, UInt_64{6}, UInt_64{7}, UInt_64{8});
      const auto b = a * v_ui64_8(UInt_64{10});
      const auto actual = swizzledBlend<3, 0, 1, 2, true, false, true, false, false, true, true, false>(a, b);
      const v_ui64_8 expected(
          UInt_64{40}, UInt_64{2}, UInt_64{20}, UInt_64{4}, UInt_64{5}, UInt_64{50}, UInt_64{60}, UInt_64{8}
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
