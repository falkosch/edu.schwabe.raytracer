#include "vectorization_tests.h"

namespace vectorization::test {
  TEST_CLASS(v_ui16_16_ConversionsTest) {
  public:
    TEST_METHOD(narrowsEachLaneWithWrapAround) {
      forEachSample<v_ui16_16>([](const v_ui16_16 &v) {
        assertLanes(
            [&](const ASizeT i) {
              return v[i];
            },
            convert<v_ui8_16>(v), L"v_ui8_16", LINE_INFO()
        );
      });
    }
  };
}
