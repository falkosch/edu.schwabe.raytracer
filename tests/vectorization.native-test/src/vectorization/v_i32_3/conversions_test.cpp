#include "vectorization_tests.h"

#include <limits>

namespace vectorization::test {
  TEST_CLASS(v_i32_3_ConversionsTest) {
  public:
    TEST_METHOD(convertsFromAndToFourComponents) {
      const v_i32_4 four(Int_32{1}, Int_32{2}, Int_32{3}, Int_32{4});
      const auto three = convert<v_i32_3>(four);
      Assert::IsTrue(allTrue(v_i32_3(Int_32{1}, Int_32{2}, Int_32{3}) == three), L"drops w", LINE_INFO());
      Assert::IsTrue(allTrue(three == convert<v_i32_3>(three)), L"identity", LINE_INFO());
      Assert::IsTrue(
          allTrue(v_i32_4(Int_32{1}, Int_32{2}, Int_32{3}, Int_32{0}) == convert<v_i32_4>(three)), L"w = 0", LINE_INFO()
      );
      Assert::IsTrue(
          allTrue(v_i32_4(Int_32{1}, Int_32{2}, Int_32{3}, Int_32{9}) == convert<v_i32_4>(three, Int_32{9})),
          L"given w", LINE_INFO()
      );
    }

    TEST_METHOD(convertsTheBitsToTheOtherSignedness) {
      const v_i32_3 given(-1, Int_32{2}, static_cast<Int_32>(0x7FFFFFFF));
      const auto other = convert<v_ui32_3>(given);
      Assert::AreEqual(static_cast<UInt_32>(given[0]), other[0], L"x", LINE_INFO());
      Assert::AreEqual(static_cast<UInt_32>(given[1]), other[1], L"y", LINE_INFO());
      Assert::AreEqual(static_cast<UInt_32>(given[2]), other[2], L"z", LINE_INFO());
      Assert::IsTrue(allTrue(given == convert<v_i32_3>(other)), L"back", LINE_INFO());
    }

    TEST_METHOD(convertsTov_f32_3) {
      const v_i32_3 given(Int_32{1}, Int_32{-2}, Int_32{1000});
      const auto actual = convert<v_f32_3>(given);
      Assert::AreEqual(Float_32{1}, x(actual), L"x", LINE_INFO());
      Assert::AreEqual(Float_32{-2}, y(actual), L"y", LINE_INFO());
      Assert::AreEqual(Float_32{1000}, z(actual), L"z", LINE_INFO());
    }

    TEST_METHOD(roundsFromv_f32_3ToTheNearestInteger) {
      const v_f32_3 given(static_cast<Float_32>(2.5), static_cast<Float_32>(-3.5), static_cast<Float_32>(7.25));
      const auto actual = convert<v_i32_3>(given);
      Assert::IsTrue(
          allTrue(v_i32_3(Int_32{2}, Int_32{-4}, Int_32{7}) == actual), L"halfway cases to the even one", LINE_INFO()
      );
      const v_f32_3 withNaNInW = v_f32_3(
          v_f32_4(Float_32{1}, Float_32{2}, Float_32{3}, std::numeric_limits<Float_32>::quiet_NaN()).components
      );
      Assert::IsTrue(
          allTrue(v_i32_3(Int_32{1}, Int_32{2}, Int_32{3}) == convert<v_i32_3>(withNaNInW)), L"the fourth lane",
          LINE_INFO()
      );
    }

    TEST_METHOD(roundsXYZOfFourComponents) {
      const v_f32_4 given(
          static_cast<Float_32>(2.5), static_cast<Float_32>(-3.5), static_cast<Float_32>(7.25), Float_32{9}
      );
      Assert::IsTrue(
          allTrue(v_i32_3(Int_32{2}, Int_32{-4}, Int_32{7}) == convert<v_i32_3>(given)), L"x, y and z", LINE_INFO()
      );
    }
  };
}
