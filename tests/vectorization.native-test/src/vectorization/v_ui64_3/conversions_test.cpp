#include "vectorization_tests.h"

#include <limits>

namespace vectorization::test {
  TEST_CLASS(v_ui64_3_ConversionsTest) {
  public:
    TEST_METHOD(convertsFromAndToFourComponents) {
      const v_ui64_4 four(UInt_64{1}, UInt_64{2}, UInt_64{3}, UInt_64{4});
      const auto three = convert<v_ui64_3>(four);
      Assert::IsTrue(allTrue(v_ui64_3(UInt_64{1}, UInt_64{2}, UInt_64{3}) == three), L"drops w", LINE_INFO());
      Assert::IsTrue(allTrue(three == convert<v_ui64_3>(three)), L"identity", LINE_INFO());
      Assert::IsTrue(
          allTrue(v_ui64_4(UInt_64{1}, UInt_64{2}, UInt_64{3}, UInt_64{0}) == convert<v_ui64_4>(three)), L"w = 0",
          LINE_INFO()
      );
      Assert::IsTrue(
          allTrue(v_ui64_4(UInt_64{1}, UInt_64{2}, UInt_64{3}, UInt_64{9}) == convert<v_ui64_4>(three, UInt_64{9})),
          L"given w", LINE_INFO()
      );
    }

    TEST_METHOD(convertsTheBitsToTheOtherSignedness) {
      const v_ui64_3 given(static_cast<UInt_64>(-1), UInt_64{2}, static_cast<UInt_64>(0x7FFFFFFFFFFFFFFF));
      const auto other = convert<v_i64_3>(given);
      Assert::AreEqual(static_cast<Int_64>(given[0]), other[0], L"x", LINE_INFO());
      Assert::AreEqual(static_cast<Int_64>(given[1]), other[1], L"y", LINE_INFO());
      Assert::AreEqual(static_cast<Int_64>(given[2]), other[2], L"z", LINE_INFO());
      Assert::IsTrue(allTrue(given == convert<v_ui64_3>(other)), L"back", LINE_INFO());
    }
  };
}
