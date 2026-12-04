#include "vectorization_tests.h"

#include <limits>

namespace vectorization::test {
  TEST_CLASS(v_i32_2_ConversionsTest) {
  public:
    TEST_METHOD(convertsFromAndToFourComponents) {
      const v_i32_4 four(Int_32{1}, Int_32{2}, Int_32{3}, Int_32{4});
      const auto two = convert<v_i32_2>(four);
      Assert::IsTrue(allTrue(v_i32_2(Int_32{1}, Int_32{2}) == two), L"drops z and w", LINE_INFO());
      Assert::IsTrue(allTrue(two == convert<v_i32_2>(two)), L"identity", LINE_INFO());
      Assert::IsTrue(
          allTrue(v_i32_4(Int_32{1}, Int_32{2}, Int_32{0}, Int_32{0}) == convert<v_i32_4>(two)), L"z = w = 0",
          LINE_INFO()
      );
    }

    TEST_METHOD(convertsTheBitsToTheOtherSignedness) {
      const v_i32_2 given(-1, static_cast<Int_32>(0x7FFFFFFF));
      const auto other = convert<v_ui32_2>(given);
      Assert::AreEqual(static_cast<UInt_32>(given[0]), other[0], L"x", LINE_INFO());
      Assert::AreEqual(static_cast<UInt_32>(given[1]), other[1], L"y", LINE_INFO());
      Assert::IsTrue(allTrue(given == convert<v_i32_2>(other)), L"back", LINE_INFO());
    }

    TEST_METHOD(convertsToV_f32_2) {
      const auto actual = convert<v_f32_2>(v_i32_2(Int_32{1000}, Int_32{-2}));
      Assert::AreEqual(1000.0f, x(actual), L"x", LINE_INFO());
      Assert::AreEqual(-2.0f, y(actual), L"y", LINE_INFO());
    }

    TEST_METHOD(roundsFromV_f32_2ToTheNearestInteger) {
      Assert::IsTrue(
          allTrue(v_i32_2(Int_32{2}, Int_32{-4}) == convert<v_i32_2>(v_f32_2(2.5f, -3.5f))),
          L"halfway cases to the even one", LINE_INFO()
      );
      const v_f32_2 withNaNAbove(v_f32_4(1.0f, 2.0f, std::numeric_limits<Float_32>::quiet_NaN(), 3.0f).components);
      Assert::IsTrue(
          allTrue(v_i32_2(Int_32{1}, Int_32{2}) == convert<v_i32_2>(withNaNAbove)), L"the upper lanes", LINE_INFO()
      );
    }
  };
}
