#include "vectorization_tests.h"

namespace vectorization::test {
  TEST_CLASS(v_ui16_8_SwizzledBlendsTest) {
  public:
    static v_ui16_8 first() {
      return lanesOf<v_ui16_8>([](const ASizeT i) {
        return i + 1;
      });
    }

    static v_ui16_8 second() {
      return lanesOf<v_ui16_8>([](const ASizeT i) {
        return i + 101;
      });
    }

    TEST_METHOD(swizzlesBothAndBlendsBySelectors) {
      assertLanes(
          [](const ASizeT i) {
            const auto source = (7 - i);
            return i % 2 == 1 ? source + 101 : source + 1;
          },
          swizzledBlend<7, 6, 5, 4, 3, 2, 1, 0, false, true, false, true, false, true, false, true>(first(), second()),
          L"reversed, odd lanes of the second", LINE_INFO()
      );
    }

    TEST_METHOD(swizzlesBothAndBlendsByMask) {
      const auto mask = lanesOf<v_ui16_8>([](const ASizeT i) {
        return laneMask(i % 3 == 0);
      });
      assertLanes(
          [](const ASizeT i) {
            const auto source = (7 - i);
            return i % 3 == 0 ? source + 101 : source + 1;
          },
          swizzledBlendMasked<7, 6, 5, 4, 3, 2, 1, 0>(first(), second(), mask),
          L"reversed, every third lane of the second", LINE_INFO()
      );
    }
  };
}
