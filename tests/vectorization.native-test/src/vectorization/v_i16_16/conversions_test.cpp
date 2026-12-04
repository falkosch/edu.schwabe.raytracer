#include "vectorization_tests.h"

namespace vectorization::test {
  TEST_CLASS(v_i16_16_ConversionsTest) {
  public:
    TEST_METHOD(narrowsEachLaneWithWrapAround) {
      forEachSample<v_i16_16>([](const v_i16_16 &v) {
        assertLanes(
            [&](const ASizeT i) {
              return v[i];
            },
            convert<v_i8_16>(v), L"v_i8_16", LINE_INFO()
        );
      });
    }
  };
}
