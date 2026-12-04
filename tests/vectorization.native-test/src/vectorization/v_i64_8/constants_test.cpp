#include "vectorization_tests.h"

namespace vectorization::test {
  TEST_CLASS(v_i64_8_ConstantsTest) {
  public:
    TEST_METHOD(zeroFillsAllLanes) {
      assertLanes(
          [&](ASizeT) {
            return 0;
          },
          Zero<v_i64_8>(), L"Zero", LINE_INFO()
      );
    }

    TEST_METHOD(oneFillsAllLanes) {
      assertLanes(
          [&](ASizeT) {
            return 1;
          },
          One<v_i64_8>(), L"One", LINE_INFO()
      );
    }

    TEST_METHOD(negativeOneFillsAllLanes) {
      assertLanes(
          [&](ASizeT) {
            return -1;
          },
          NegativeOne<v_i64_8>(), L"NegativeOne", LINE_INFO()
      );
    }
  };
}
