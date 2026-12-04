#include "vectorization_tests.h"

namespace vectorization::test {
  TEST_CLASS(v_ui16_8_ConversionsTest) {
  public:
    TEST_METHOD(widensEachLane) {
      forEachSample<v_ui16_8>([](const v_ui16_8 &v) {
        assertLanes(
            [&](const ASizeT i) {
              return v[i];
            },
            convert<v_ui32_8>(v), L"v_ui32_8", LINE_INFO()
        );
      });
    }
  };
}
