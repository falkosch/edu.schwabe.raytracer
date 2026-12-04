#include "vectorization_tests.h"

#include <limits>

namespace vectorization::test {
  TEST_CLASS(v_ui32_3_ConversionsTest) {
  public:
    TEST_METHOD(convertsFromAndToFourComponents) {
      const v_ui32_4 four(UInt_32{1}, UInt_32{2}, UInt_32{3}, UInt_32{4});
      const auto three = convert<v_ui32_3>(four);
      Assert::IsTrue(allTrue(v_ui32_3(UInt_32{1}, UInt_32{2}, UInt_32{3}) == three), L"drops w", LINE_INFO());
      Assert::IsTrue(allTrue(three == convert<v_ui32_3>(three)), L"identity", LINE_INFO());
      Assert::IsTrue(
          allTrue(v_ui32_4(UInt_32{1}, UInt_32{2}, UInt_32{3}, UInt_32{0}) == convert<v_ui32_4>(three)), L"w = 0",
          LINE_INFO()
      );
      Assert::IsTrue(
          allTrue(v_ui32_4(UInt_32{1}, UInt_32{2}, UInt_32{3}, UInt_32{9}) == convert<v_ui32_4>(three, UInt_32{9})),
          L"given w", LINE_INFO()
      );
    }

    TEST_METHOD(convertsTheBitsToTheOtherSignedness) {
      const v_ui32_3 given(static_cast<UInt_32>(-1), UInt_32{2}, static_cast<UInt_32>(0x7FFFFFFF));
      const auto other = convert<v_i32_3>(given);
      Assert::AreEqual(static_cast<Int_32>(given[0]), other[0], L"x", LINE_INFO());
      Assert::AreEqual(static_cast<Int_32>(given[1]), other[1], L"y", LINE_INFO());
      Assert::AreEqual(static_cast<Int_32>(given[2]), other[2], L"z", LINE_INFO());
      Assert::IsTrue(allTrue(given == convert<v_ui32_3>(other)), L"back", LINE_INFO());
    }

    TEST_METHOD(convertsTov_f32_3) {
      const v_ui32_3 given(UInt_32{1}, UInt_32{2}, UInt_32{1000});
      const auto actual = convert<v_f32_3>(given);
      Assert::AreEqual(Float_32{1}, x(actual), L"x", LINE_INFO());
      Assert::AreEqual(Float_32{2}, y(actual), L"y", LINE_INFO());
      Assert::AreEqual(Float_32{1000}, z(actual), L"z", LINE_INFO());
    }
  };
}
