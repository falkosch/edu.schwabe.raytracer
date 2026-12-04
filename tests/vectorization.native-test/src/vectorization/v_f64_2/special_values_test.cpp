#include "vectorization_tests.h"

#include <cmath>

namespace vectorization::test {
  TEST_CLASS(v_f64_2_SpecialValuesTest) {
  public:
    // Two lanes hold half of the special values each
    static v_f64_2 negativeZeroAndNaN() {
      return v_f64_2(NegativeZero<Float_64>(), NotANumber<Float_64>());
    }

    static v_f64_2 infinities() {
      return v_f64_2(Infinity<Float_64>(), NegativeInfinity<Float_64>());
    }

    static void assertNegativeZero(const Float_64 actual, const wchar_t *message) {
      Assert::AreEqual(0.0, actual, message, LINE_INFO());
      Assert::IsTrue(std::signbit(actual), message, LINE_INFO());
    }

    static void assertPositiveZero(const Float_64 actual, const wchar_t *message) {
      Assert::AreEqual(0.0, actual, message, LINE_INFO());
      Assert::IsFalse(std::signbit(actual), message, LINE_INFO());
    }

    static void assertNegativeZeroAndNaN(const v_f64_2 &actual) {
      assertNegativeZero(x(actual), L"X: -0.0 not preserved");
      Assert::IsTrue(std::isnan(y(actual)), L"Y: NaN not preserved", LINE_INFO());
    }

    static void assertInfinities(const v_f64_2 &actual) {
      Assert::AreEqual(Infinity<Float_64>(), x(actual), L"X: +inf not preserved", LINE_INFO());
      Assert::AreEqual(NegativeInfinity<Float_64>(), y(actual), L"Y: -inf not preserved", LINE_INFO());
    }

    // -- Blends, selects, swizzles and accessors preserve special values --

    TEST_METHOD(blendPreservesSpecialValues) {
      const v_f64_2 normal{1.0, 2.0};
      assertNegativeZeroAndNaN(blend<true, true>(normal, negativeZeroAndNaN()));
      assertNegativeZeroAndNaN(blend<false, false>(negativeZeroAndNaN(), normal));
      assertInfinities(blend<true, true>(normal, infinities()));
      assertNegativeZero(x(blend<false, true>(negativeZeroAndNaN(), normal)), L"-0.0 not preserved in blend");
      Assert::IsTrue(std::isnan(y(blend<true, false>(negativeZeroAndNaN(), normal))), L"NaN in blend", LINE_INFO());
    }

    TEST_METHOD(blendMaskedPreservesSpecialValues) {
      const v_f64_2 normal{1.0, 2.0};
      assertNegativeZeroAndNaN(blendMasked(normal, negativeZeroAndNaN(), MaskAll<v_f64_2>()));
      assertInfinities(blendMasked(infinities(), normal, MaskNone<v_f64_2>()));
    }

    TEST_METHOD(selectPreservesSpecialValues) {
      const v_f64_2 normal{1.0, 2.0};
      assertNegativeZeroAndNaN(select(true, negativeZeroAndNaN(), normal));
      assertNegativeZeroAndNaN(select(false, normal, negativeZeroAndNaN()));
      assertInfinities(select(MaskAll<v_f64_2>(), infinities(), normal));
    }

    TEST_METHOD(swizzlePreservesSpecialValues) {
      const auto swapped = yx(negativeZeroAndNaN());
      Assert::IsTrue(std::isnan(x(swapped)), L"NaN not preserved", LINE_INFO());
      assertNegativeZero(y(swapped), L"-0.0 not preserved");

      const auto negativeZeros = xx(negativeZeroAndNaN());
      assertNegativeZero(x(negativeZeros), L"-0.0 not preserved after broadcast X");
      assertNegativeZero(y(negativeZeros), L"-0.0 not preserved after broadcast Y");

      const auto negativeInfinities = yy(infinities());
      Assert::AreEqual(NegativeInfinity<Float_64>(), x(negativeInfinities), L"-inf after broadcast", LINE_INFO());
      Assert::AreEqual(NegativeInfinity<Float_64>(), y(negativeInfinities), L"-inf after broadcast", LINE_INFO());
    }

    TEST_METHOD(replaceComponentPreservesOtherSpecialValues) {
      const auto withNaN = replaceX(negativeZeroAndNaN(), 42.0);
      Assert::AreEqual(42.0, x(withNaN), L"replaced value mismatch", LINE_INFO());
      Assert::IsTrue(std::isnan(y(withNaN)), L"NaN not preserved after replace", LINE_INFO());

      const auto withNegativeZero = replaceY(negativeZeroAndNaN(), 42.0);
      assertNegativeZero(x(withNegativeZero), L"-0.0 not preserved after replace");
      Assert::AreEqual(42.0, y(withNegativeZero), L"replaced value mismatch", LINE_INFO());
    }

    // -- Arithmetic edge cases with denormals and extremes --
    // Operands go through opaque() so that constant folding cannot replace the SIMD instructions under test.

    TEST_METHOD(additionWithDenormals) {
      const auto denorm = opaque(v_f64_2(std::numeric_limits<Float_64>::denorm_min()));
      const auto actual = denorm + denorm;
      const auto expected = 2.0 * std::numeric_limits<Float_64>::denorm_min();
      Assert::AreEqual(expected, x(actual), L"X: denorm addition mismatch", LINE_INFO());
      Assert::AreEqual(expected, y(actual), L"Y: denorm addition mismatch", LINE_INFO());
    }

    TEST_METHOD(multiplicationOverflow) {
      const auto actual = opaque(v_f64_2(std::numeric_limits<Float_64>::max())) * opaque(Two<v_f64_2>());
      Assert::AreEqual(Infinity<Float_64>(), x(actual), L"max*2 should overflow to inf", LINE_INFO());
    }

    TEST_METHOD(divisionByZeroProducesInfinity) {
      const auto actual = opaque(v_f64_2(1.0, -1.0)) / opaque(Zero<v_f64_2>());
      assertInfinities(actual);
    }

    TEST_METHOD(negativeZeroArithmetic) {
      const auto negZero = opaque(NegativeZero<v_f64_2>());
      assertPositiveZero(x(negZero + opaque(Zero<v_f64_2>())), L"-0 + 0 should be positive zero");
      assertPositiveZero(x(negZero * opaque(NegativeZero<v_f64_2>())), L"-0 * -0 should be positive zero");
      assertNegativeZero(x(opaque(One<v_f64_2>()) * negZero), L"1 * -0 should be negative zero");
      assertPositiveZero(x(abs(negZero)), L"abs(-0) should be positive zero");
    }

    TEST_METHOD(infinityArithmetic) {
      const auto inf = opaque(Infinity<v_f64_2>());
      const auto negInf = opaque(NegativeInfinity<v_f64_2>());
      Assert::AreEqual(Infinity<Float_64>(), x(inf + opaque(One<v_f64_2>())), L"inf+1 should be inf", LINE_INFO());
      Assert::IsTrue(std::isnan(x(inf - opaque(inf))), L"inf-inf should be NaN", LINE_INFO());
      Assert::IsTrue(std::isnan(x(inf * opaque(Zero<v_f64_2>()))), L"inf*0 should be NaN", LINE_INFO());
      Assert::AreEqual(NegativeInfinity<Float_64>(), x(negInf + negInf), L"-inf+-inf should be -inf", LINE_INFO());
    }

    TEST_METHOD(nanPropagation) {
      const auto nan = opaque(NotANumber<v_f64_2>());
      const auto one = opaque(One<v_f64_2>());
      Assert::IsTrue(std::isnan(x(nan + one)), L"NaN+1 should be NaN", LINE_INFO());
      Assert::IsTrue(std::isnan(x(nan - one)), L"NaN-1 should be NaN", LINE_INFO());
      Assert::IsTrue(std::isnan(x(nan * one)), L"NaN*1 should be NaN", LINE_INFO());
      Assert::IsTrue(std::isnan(x(nan / one)), L"NaN/1 should be NaN", LINE_INFO());
    }

    // -- Comparison edge cases --

    TEST_METHOD(comparisonsFollowIEEE754) {
      Assert::IsTrue(
          allTrue(opaque(NegativeZero<v_f64_2>()) == opaque(Zero<v_f64_2>())), L"-0 should equal +0", LINE_INFO()
      );
      const auto nan = opaque(NotANumber<v_f64_2>());
      Assert::IsTrue(allFalse(nan == opaque(NotANumber<v_f64_2>())), L"NaN == NaN should be false", LINE_INFO());
      Assert::IsTrue(allTrue(nan != opaque(NotANumber<v_f64_2>())), L"NaN != NaN should be true", LINE_INFO());
    }
  };
}
