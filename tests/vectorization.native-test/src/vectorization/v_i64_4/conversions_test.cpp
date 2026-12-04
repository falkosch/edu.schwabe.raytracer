#include "vectorization_tests.h"

namespace vectorization::test {
  TEST_CLASS(v_i64_4_ConversionsTest) {
  public:
    TEST_METHOD(convertsOneBoolToEveryLanesMask) {
      Assert::IsTrue(allTrue(convert<v_i64_4>(true) == MaskAll<v_i64_4>()), L"true", LINE_INFO());
      Assert::IsTrue(allTrue(convert<v_i64_4>(false) == Zero<v_i64_4>()), L"false", LINE_INFO());
      Assert::IsTrue(allTrue(convert<v_ui64_4>(true) == MaskAll<v_ui64_4>()), L"unsigned true", LINE_INFO());
      Assert::IsTrue(allTrue(convert<v_ui64_4>(false) == Zero<v_ui64_4>()), L"unsigned false", LINE_INFO());
    }

    TEST_METHOD(convertsTwoBoolsToTheMasksOfXAndY) {
      Assert::IsTrue(allTrue(convert<v_i64_4>(true, false) == MaskX<v_i64_4>()), L"x", LINE_INFO());
      Assert::IsTrue(allTrue(convert<v_i64_4>(false, true) == MaskY<v_i64_4>()), L"y", LINE_INFO());
      Assert::IsTrue(allTrue(convert<v_i64_4>(true, true) == MaskXY<v_i64_4>()), L"x and y", LINE_INFO());
      Assert::IsTrue(allTrue(convert<v_ui64_4>(false, true) == MaskY<v_ui64_4>()), L"unsigned y", LINE_INFO());
      Assert::IsTrue(allTrue(convert<v_ui64_4>(true, true) == MaskXY<v_ui64_4>()), L"unsigned x and y", LINE_INFO());
    }
  };
}
