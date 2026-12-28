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

    TEST_METHOD(oneXYZWHaveOneInTheirComponentOfBothHalves) {
      assertLanes(
          [](const ASizeT i) {
            return i % 4 == 0 ? 1 : 0;
          },
          OneX<v_ui64_8>(), L"OneX", LINE_INFO()
      );
      assertLanes(
          [](const ASizeT i) {
            return i % 4 == 1 ? 1 : 0;
          },
          OneY<v_ui64_8>(), L"OneY", LINE_INFO()
      );
      assertLanes(
          [](const ASizeT i) {
            return i % 4 == 2 ? 1 : 0;
          },
          OneZ<v_ui64_8>(), L"OneZ", LINE_INFO()
      );
      assertLanes(
          [](const ASizeT i) {
            return i % 4 == 3 ? 1 : 0;
          },
          OneW<v_ui64_8>(), L"OneW", LINE_INFO()
      );
    }
  };
}
