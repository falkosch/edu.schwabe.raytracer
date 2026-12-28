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

    TEST_METHOD(oneXYZWHaveOneInTheirComponentOfBothHalves) {
      assertLanes(
          [](const ASizeT i) {
            return i % 4 == 0 ? 1 : 0;
          },
          OneX<v_i64_8>(), L"OneX", LINE_INFO()
      );
      assertLanes(
          [](const ASizeT i) {
            return i % 4 == 1 ? 1 : 0;
          },
          OneY<v_i64_8>(), L"OneY", LINE_INFO()
      );
      assertLanes(
          [](const ASizeT i) {
            return i % 4 == 2 ? 1 : 0;
          },
          OneZ<v_i64_8>(), L"OneZ", LINE_INFO()
      );
      assertLanes(
          [](const ASizeT i) {
            return i % 4 == 3 ? 1 : 0;
          },
          OneW<v_i64_8>(), L"OneW", LINE_INFO()
      );
    }
  };
}
