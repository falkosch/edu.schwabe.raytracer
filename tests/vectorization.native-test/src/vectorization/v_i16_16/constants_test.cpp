#include "vectorization_tests.h"

namespace vectorization::test {
  TEST_CLASS(v_i16_16_ConstantsTest) {
  public:
    TEST_METHOD(zeroInAllLanes) {
      assertLanes(
          [](ASizeT) {
            return 0;
          },
          Zero<v_i16_16>(), L"Zero", LINE_INFO()
      );
    }

    TEST_METHOD(oneInAllLanes) {
      assertLanes(
          [](ASizeT) {
            return 1;
          },
          One<v_i16_16>(), L"One", LINE_INFO()
      );
    }

    TEST_METHOD(twoInAllLanes) {
      assertLanes(
          [](ASizeT) {
            return 2;
          },
          Two<v_i16_16>(), L"Two", LINE_INFO()
      );
    }

    TEST_METHOD(negativeOneInAllLanes) {
      assertLanes(
          [](ASizeT) {
            return -1;
          },
          NegativeOne<v_i16_16>(), L"NegativeOne", LINE_INFO()
      );
    }

    TEST_METHOD(negativeTwoInAllLanes) {
      assertLanes(
          [](ASizeT) {
            return -2;
          },
          NegativeTwo<v_i16_16>(), L"NegativeTwo", LINE_INFO()
      );
    }
  };
}
