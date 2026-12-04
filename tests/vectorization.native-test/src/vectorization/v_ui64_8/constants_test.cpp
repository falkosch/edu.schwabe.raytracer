#include "vectorization_tests.h"

namespace vectorization::test {
  TEST_CLASS(v_ui64_8_ConstantsTest) {
  public:
    TEST_METHOD(zeroFillsAllLanes) {
      assertLanes(
          [&](ASizeT) {
            return 0;
          },
          Zero<v_ui64_8>(), L"Zero", LINE_INFO()
      );
    }

    TEST_METHOD(oneFillsAllLanes) {
      assertLanes(
          [&](ASizeT) {
            return 1;
          },
          One<v_ui64_8>(), L"One", LINE_INFO()
      );
    }
  };
}
