#include "vectorization_tests.h"

#include <limits>

namespace vectorization::test {
  TEST_CLASS(v_ui32_2_ConversionsTest) {
  public:
    TEST_METHOD(convertsFromAndToFourComponents) {
      const v_ui32_4 four(UInt_32{1}, UInt_32{2}, UInt_32{3}, UInt_32{4});
      const auto two = convert<v_ui32_2>(four);
      Assert::IsTrue(allTrue(v_ui32_2(UInt_32{1}, UInt_32{2}) == two), L"drops z and w", LINE_INFO());
      Assert::IsTrue(allTrue(two == convert<v_ui32_2>(two)), L"identity", LINE_INFO());
      Assert::IsTrue(
          allTrue(v_ui32_4(UInt_32{1}, UInt_32{2}, UInt_32{0}, UInt_32{0}) == convert<v_ui32_4>(two)), L"z = w = 0",
          LINE_INFO()
      );
    }

    TEST_METHOD(convertsTheBitsToTheOtherSignedness) {
      const v_ui32_2 given(static_cast<UInt_32>(-1), static_cast<UInt_32>(0x7FFFFFFF));
      const auto other = convert<v_i32_2>(given);
      Assert::AreEqual(static_cast<Int_32>(given[0]), other[0], L"x", LINE_INFO());
      Assert::AreEqual(static_cast<Int_32>(given[1]), other[1], L"y", LINE_INFO());
      Assert::IsTrue(allTrue(given == convert<v_ui32_2>(other)), L"back", LINE_INFO());
    }

    TEST_METHOD(convertsToV_f32_2) {
      const auto actual = convert<v_f32_2>(v_ui32_2(UInt_32{1000}, UInt_32{2}));
      Assert::AreEqual(1000.0f, x(actual), L"x", LINE_INFO());
      Assert::AreEqual(2.0f, y(actual), L"y", LINE_INFO());
    }
  };
}
