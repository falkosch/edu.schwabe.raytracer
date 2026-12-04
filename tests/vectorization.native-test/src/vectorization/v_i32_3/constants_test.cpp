#include "vectorization_tests.h"

namespace vectorization::test {
  TEST_CLASS(v_i32_3_ConstantsTest) {
  public:
    TEST_METHOD(definesTheConstantsOfThreeComponents) {
      assertLanes(
          [](ASizeT) {
            return 0;
          },
          Zero<v_i32_3>(), L"Zero", LINE_INFO()
      );
      assertLanes(
          [](ASizeT) {
            return 1;
          },
          One<v_i32_3>(), L"One", LINE_INFO()
      );
      assertLanes(
          [](ASizeT) {
            return 2;
          },
          Two<v_i32_3>(), L"Two", LINE_INFO()
      );
      assertLanes(
          [](const ASizeT i) {
            return i == 0 ? 1 : 0;
          },
          OneX<v_i32_3>(), L"OneX", LINE_INFO()
      );
      assertLanes(
          [](const ASizeT i) {
            return i == 1 ? 1 : 0;
          },
          OneY<v_i32_3>(), L"OneY", LINE_INFO()
      );
      assertLanes(
          [](const ASizeT i) {
            return i == 2 ? 1 : 0;
          },
          OneZ<v_i32_3>(), L"OneZ", LINE_INFO()
      );
      assertLanes(
          [](ASizeT) {
            return -1;
          },
          NegativeOne<v_i32_3>(), L"NegativeOne", LINE_INFO()
      );
      assertLanes(
          [](ASizeT) {
            return -2;
          },
          NegativeTwo<v_i32_3>(), L"NegativeTwo", LINE_INFO()
      );
      assertLanes(
          [](ASizeT) {
            return -1;
          },
          MaskAll<v_i32_3>(), L"MaskAll", LINE_INFO()
      );
      assertLanes(
          [](const ASizeT i) {
            return i == 0 ? -1 : 0;
          },
          MaskX<v_i32_3>(), L"MaskX", LINE_INFO()
      );
      assertLanes(
          [](const ASizeT i) {
            return i == 1 ? -1 : 0;
          },
          MaskY<v_i32_3>(), L"MaskY", LINE_INFO()
      );
      assertLanes(
          [](const ASizeT i) {
            return i == 2 ? -1 : 0;
          },
          MaskZ<v_i32_3>(), L"MaskZ", LINE_INFO()
      );
      assertLanes(
          [](const ASizeT i) {
            return i < 2 ? -1 : 0;
          },
          MaskXY<v_i32_3>(), L"MaskXY", LINE_INFO()
      );
      assertLanes(
          [](const ASizeT i) {
            return i > 0 ? -1 : 0;
          },
          MaskYZ<v_i32_3>(), L"MaskYZ", LINE_INFO()
      );
      assertLanes(
          [](ASizeT) {
            return -1;
          },
          MaskXYZ<v_i32_3>(), L"MaskXYZ", LINE_INFO()
      );
    }
  };
}
