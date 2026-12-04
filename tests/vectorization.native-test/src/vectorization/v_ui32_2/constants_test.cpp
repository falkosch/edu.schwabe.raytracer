#include "vectorization_tests.h"

namespace vectorization::test {
  TEST_CLASS(v_ui32_2_ConstantsTest) {
  public:
    TEST_METHOD(definesTheConstantsOfTwoComponents) {
      assertLanes(
          [](ASizeT) {
            return 0;
          },
          Zero<v_ui32_2>(), L"Zero", LINE_INFO()
      );
      assertLanes(
          [](ASizeT) {
            return 1;
          },
          One<v_ui32_2>(), L"One", LINE_INFO()
      );
      assertLanes(
          [](ASizeT) {
            return 2;
          },
          Two<v_ui32_2>(), L"Two", LINE_INFO()
      );
      assertLanes(
          [](const ASizeT i) {
            return i == 0 ? 1 : 0;
          },
          OneX<v_ui32_2>(), L"OneX", LINE_INFO()
      );
      assertLanes(
          [](const ASizeT i) {
            return i == 1 ? 1 : 0;
          },
          OneY<v_ui32_2>(), L"OneY", LINE_INFO()
      );
      assertLanes(
          [](ASizeT) {
            return -1;
          },
          MaskAll<v_ui32_2>(), L"MaskAll", LINE_INFO()
      );
      assertLanes(
          [](const ASizeT i) {
            return i == 0 ? -1 : 0;
          },
          MaskX<v_ui32_2>(), L"MaskX", LINE_INFO()
      );
      assertLanes(
          [](const ASizeT i) {
            return i == 1 ? -1 : 0;
          },
          MaskY<v_ui32_2>(), L"MaskY", LINE_INFO()
      );
      assertLanes(
          [](ASizeT) {
            return -1;
          },
          MaskXY<v_ui32_2>(), L"MaskXY", LINE_INFO()
      );
    }
  };
}
