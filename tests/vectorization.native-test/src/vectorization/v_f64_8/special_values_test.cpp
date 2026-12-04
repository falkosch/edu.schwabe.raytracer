#include "vectorization_tests.h"

namespace vectorization::test {
  TEST_CLASS(v_f64_8_SpecialValuesTest) {
  public:
    // Operands go through opaque() so that constant folding cannot replace the SIMD instructions under test.

    TEST_METHOD(nanPropagates) {
      const auto nan = opaque(NotANumber<v_f64_8>());
      const auto one = opaque(One<v_f64_8>());
      Assert::IsTrue(allTrue(isNaN(nan + one)), L"NaN + 1", LINE_INFO());
      Assert::IsTrue(allTrue(isNaN(nan - one)), L"NaN - 1", LINE_INFO());
      Assert::IsTrue(allTrue(isNaN(nan * one)), L"NaN * 1", LINE_INFO());
      Assert::IsTrue(allTrue(isNaN(nan / one)), L"NaN / 1", LINE_INFO());
    }

    TEST_METHOD(infinitiesFollowTheArithmetic) {
      const auto infinity = opaque(Infinity<v_f64_8>());
      const auto one = opaque(One<v_f64_8>());
      assertLanes(
          [&](ASizeT) {
            return Infinity<Float_64>();
          },
          infinity + one, L"inf + 1", LINE_INFO()
      );
      assertLanes(
          [&](ASizeT) {
            return NegativeInfinity<Float_64>();
          },
          -infinity * one, L"-inf * 1", LINE_INFO()
      );
      assertLanes(
          [&](ASizeT) {
            return 0.0;
          },
          one / infinity, L"1 / inf", LINE_INFO()
      );
      Assert::IsTrue(allTrue(isNaN(infinity - infinity)), L"inf - inf", LINE_INFO());
      Assert::IsTrue(allTrue(isNaN(opaque(Zero<v_f64_8>()) * infinity)), L"0 * inf", LINE_INFO());
    }

    TEST_METHOD(negativeZeroEqualsZero) {
      const auto zero = opaque(NegativeZero<v_f64_8>());
      Assert::IsTrue(allTrue(zero == Zero<v_f64_8>()), L"-0 == 0", LINE_INFO());
      Assert::AreEqual(Int_64{0}, isNegative(abs(zero)), L"abs(-0)", LINE_INFO());
      Assert::AreEqual(Int_64{0xFF}, isNegative(-opaque(Zero<v_f64_8>())), L"-(0)", LINE_INFO());
    }

    TEST_METHOD(comparisonsWithNaNAreFalseButUnequal) {
      const auto nan = opaque(NotANumber<v_f64_8>());
      Assert::IsTrue(allFalse(nan == nan), L"NaN == NaN", LINE_INFO());
      Assert::IsTrue(allFalse(nan < nan), L"NaN < NaN", LINE_INFO());
      Assert::IsTrue(allFalse(nan > nan), L"NaN > NaN", LINE_INFO());
      Assert::IsTrue(allFalse(nan <= nan), L"NaN <= NaN", LINE_INFO());
      Assert::IsTrue(allFalse(nan >= nan), L"NaN >= NaN", LINE_INFO());
      Assert::IsTrue(allTrue(nan != nan), L"NaN != NaN", LINE_INFO());
    }
  };
}
