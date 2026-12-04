#include "vectorization_tests.h"

namespace vectorization::test {
  TEST_CLASS(v_ui16_16_ConstantsTest) {
  public:
    TEST_METHOD(zeroInAllLanes) {
      assertLanes(
          [](ASizeT) {
            return 0;
          },
          Zero<v_ui16_16>(), L"Zero", LINE_INFO()
      );
    }

    TEST_METHOD(oneInAllLanes) {
      assertLanes(
          [](ASizeT) {
            return 1;
          },
          One<v_ui16_16>(), L"One", LINE_INFO()
      );
    }

    TEST_METHOD(twoInAllLanes) {
      assertLanes(
          [](ASizeT) {
            return 2;
          },
          Two<v_ui16_16>(), L"Two", LINE_INFO()
      );
    }
  };
}
