#include "vectorization_tests.h"

namespace vectorization::test {
  TEST_CLASS(NarrowTest) {
  public:
    TEST_METHOD(keepsTheLower16BitsOf32BitLanes) {
      forEachSamplePair<v_ui32_4>([](const v_ui32_4 &a, const v_ui32_4 &b) {
        assertLanes(
            [&](const ASizeT i) {
              return i < 4 ? a[i] : b[i - 4];
            },
            v_ui16_8(narrowTo16(a.components, b.components)), L"narrowTo16", LINE_INFO()
        );
      });
    }

    TEST_METHOD(keepsTheLower8BitsOf16BitLanes) {
      forEachSamplePair<v_ui16_8>([](const v_ui16_8 &a, const v_ui16_8 &b) {
        assertLanes(
            [&](const ASizeT i) {
              return i < 8 ? a[i] : b[i - 8];
            },
            v_ui8_16(narrowTo8(a.components, b.components)), L"narrowTo8", LINE_INFO()
        );
      });
    }
  };
}
