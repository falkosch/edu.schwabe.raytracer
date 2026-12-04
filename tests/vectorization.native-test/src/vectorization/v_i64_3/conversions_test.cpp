#include "vectorization_tests.h"

#include <limits>

namespace vectorization::test {
  TEST_CLASS(v_i64_3_ConversionsTest) {
  public:
    TEST_METHOD(convertsFromAndToFourComponents) {
      const v_i64_4 four(Int_64{1}, Int_64{2}, Int_64{3}, Int_64{4});
      const auto three = convert<v_i64_3>(four);
      Assert::IsTrue(allTrue(v_i64_3(Int_64{1}, Int_64{2}, Int_64{3}) == three), L"drops w", LINE_INFO());
      Assert::IsTrue(allTrue(three == convert<v_i64_3>(three)), L"identity", LINE_INFO());
      Assert::IsTrue(
          allTrue(v_i64_4(Int_64{1}, Int_64{2}, Int_64{3}, Int_64{0}) == convert<v_i64_4>(three)), L"w = 0", LINE_INFO()
      );
      Assert::IsTrue(
          allTrue(v_i64_4(Int_64{1}, Int_64{2}, Int_64{3}, Int_64{9}) == convert<v_i64_4>(three, Int_64{9})),
          L"given w", LINE_INFO()
      );
    }

    TEST_METHOD(convertsTheBitsToTheOtherSignedness) {
      const v_i64_3 given(-1, Int_64{2}, static_cast<Int_64>(0x7FFFFFFFFFFFFFFF));
      const auto other = convert<v_ui64_3>(given);
      Assert::AreEqual(static_cast<UInt_64>(given[0]), other[0], L"x", LINE_INFO());
      Assert::AreEqual(static_cast<UInt_64>(given[1]), other[1], L"y", LINE_INFO());
      Assert::AreEqual(static_cast<UInt_64>(given[2]), other[2], L"z", LINE_INFO());
      Assert::IsTrue(allTrue(given == convert<v_i64_3>(other)), L"back", LINE_INFO());
    }

    TEST_METHOD(convertsTov_f64_3) {
      const v_i64_3 given(Int_64{1}, Int_64{-2}, Int_64{1000});
      const auto actual = convert<v_f64_3>(given);
      Assert::AreEqual(Float_64{1}, x(actual), L"x", LINE_INFO());
      Assert::AreEqual(Float_64{-2}, y(actual), L"y", LINE_INFO());
      Assert::AreEqual(Float_64{1000}, z(actual), L"z", LINE_INFO());
    }

    TEST_METHOD(roundsFromv_f64_3ToTheNearestInteger) {
      const v_f64_3 given(static_cast<Float_64>(2.5), static_cast<Float_64>(-3.5), static_cast<Float_64>(7.25));
      const auto actual = convert<v_i64_3>(given);
      Assert::IsTrue(
          allTrue(v_i64_3(Int_64{2}, Int_64{-4}, Int_64{7}) == actual), L"halfway cases to the even one", LINE_INFO()
      );
      const v_f64_3 withNaNInW = v_f64_3(
          v_f64_4(Float_64{1}, Float_64{2}, Float_64{3}, std::numeric_limits<Float_64>::quiet_NaN()).components
      );
      Assert::IsTrue(
          allTrue(v_i64_3(Int_64{1}, Int_64{2}, Int_64{3}) == convert<v_i64_3>(withNaNInW)), L"the fourth lane",
          LINE_INFO()
      );
    }

    TEST_METHOD(roundsXYZOfFourComponents) {
      const v_f64_4 given(
          static_cast<Float_64>(2.5), static_cast<Float_64>(-3.5), static_cast<Float_64>(7.25), Float_64{9}
      );
      Assert::IsTrue(
          allTrue(v_i64_3(Int_64{2}, Int_64{-4}, Int_64{7}) == convert<v_i64_3>(given)), L"x, y and z", LINE_INFO()
      );
    }
  };
}
