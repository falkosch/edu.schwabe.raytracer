#include "vectorization_tests.h"

namespace vectorization::test {
  TEST_CLASS(v_f64_8_ConstantsTest) {
  public:
    TEST_METHOD(constantsFillAllLanes) {
      assertLanes(
          [](ASizeT) {
            return DegreeToRadian<Float_64>();
          },
          DegreeToRadian<v_f64_8>(), L"DegreeToRadian", LINE_INFO()
      );
      assertLanes(
          [](ASizeT) {
            return Epsilon<Float_64>();
          },
          Epsilon<v_f64_8>(), L"Epsilon", LINE_INFO()
      );
      assertLanes(
          [](ASizeT) {
            return Half<Float_64>();
          },
          Half<v_f64_8>(), L"Half", LINE_INFO()
      );
      assertLanes(
          [](ASizeT) {
            return Infinity<Float_64>();
          },
          Infinity<v_f64_8>(), L"Infinity", LINE_INFO()
      );
      assertLanes(
          [](ASizeT) {
            return NegativeInfinity<Float_64>();
          },
          NegativeInfinity<v_f64_8>(), L"NegativeInfinity", LINE_INFO()
      );
      assertLanes(
          [](ASizeT) {
            return NegativeOne<Float_64>();
          },
          NegativeOne<v_f64_8>(), L"NegativeOne", LINE_INFO()
      );
      assertLanes(
          [](ASizeT) {
            return NegativeTwo<Float_64>();
          },
          NegativeTwo<v_f64_8>(), L"NegativeTwo", LINE_INFO()
      );
      assertLanes(
          [](ASizeT) {
            return One<Float_64>();
          },
          One<v_f64_8>(), L"One", LINE_INFO()
      );
      assertLanes(
          [](ASizeT) {
            return OneHalf<Float_64>();
          },
          OneHalf<v_f64_8>(), L"OneHalf", LINE_INFO()
      );
      assertLanes(
          [](ASizeT) {
            return Pi<Float_64>();
          },
          Pi<v_f64_8>(), L"Pi", LINE_INFO()
      );
      assertLanes(
          [](ASizeT) {
            return RadianToDegree<Float_64>();
          },
          RadianToDegree<v_f64_8>(), L"RadianToDegree", LINE_INFO()
      );
      assertLanes(
          [](ASizeT) {
            return RadianToUniform<Float_64>();
          },
          RadianToUniform<v_f64_8>(), L"RadianToUniform", LINE_INFO()
      );
      assertLanes(
          [](ASizeT) {
            return ReciprocalPi<Float_64>();
          },
          ReciprocalPi<v_f64_8>(), L"ReciprocalPi", LINE_INFO()
      );
      assertLanes(
          [](ASizeT) {
            return SelfOcclusionEpsilon<Float_64>();
          },
          SelfOcclusionEpsilon<v_f64_8>(), L"SelfOcclusionEpsilon", LINE_INFO()
      );
      assertLanes(
          [](ASizeT) {
            return Sin45<Float_64>();
          },
          Sin45<v_f64_8>(), L"Sin45", LINE_INFO()
      );
      assertLanes(
          [](ASizeT) {
            return Two<Float_64>();
          },
          Two<v_f64_8>(), L"Two", LINE_INFO()
      );
      assertLanes(
          [](ASizeT) {
            return Zero<Float_64>();
          },
          Zero<v_f64_8>(), L"Zero", LINE_INFO()
      );
    }

    TEST_METHOD(negativeZeroHasItsSign) {
      const auto v = NegativeZero<v_f64_8>();
      assertLanes(
          [&](ASizeT) {
            return 0.0;
          },
          v, L"NegativeZero", LINE_INFO()
      );
      Assert::AreEqual(Int_64{0xFF}, isNegative(v), L"signs", LINE_INFO());
    }

    TEST_METHOD(notANumberIsUnequalToItself) {
      Assert::IsTrue(allTrue(isNaN(NotANumber<v_f64_8>())), L"NaN", LINE_INFO());
    }

    TEST_METHOD(masksSetAllOrNoBits) {
      Assert::IsTrue(allTrue(std::bit_cast<v_i64_8>(MaskAll<v_f64_8>())), L"MaskAll", LINE_INFO());
      Assert::IsTrue(allFalse(std::bit_cast<v_i64_8>(MaskNone<v_f64_8>())), L"MaskNone", LINE_INFO());
    }

    TEST_METHOD(oneXYZWHaveOneInTheirComponentOfBothHalves) {
      assertLanes(
          [](const ASizeT i) {
            return i % 4 == 0 ? 1 : 0;
          },
          OneX<v_f64_8>(), L"OneX", LINE_INFO()
      );
      assertLanes(
          [](const ASizeT i) {
            return i % 4 == 1 ? 1 : 0;
          },
          OneY<v_f64_8>(), L"OneY", LINE_INFO()
      );
      assertLanes(
          [](const ASizeT i) {
            return i % 4 == 2 ? 1 : 0;
          },
          OneZ<v_f64_8>(), L"OneZ", LINE_INFO()
      );
      assertLanes(
          [](const ASizeT i) {
            return i % 4 == 3 ? 1 : 0;
          },
          OneW<v_f64_8>(), L"OneW", LINE_INFO()
      );
    }
  };
}
