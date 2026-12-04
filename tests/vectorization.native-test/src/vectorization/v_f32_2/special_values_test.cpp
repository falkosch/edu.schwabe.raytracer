#include "vectorization_tests.h"

#include <array>
#include <cmath>

namespace vectorization::test {
  TEST_CLASS(v_f32_2_SpecialValuesTest) {
  public:
    static constexpr Float_32 Tolerance = 1e-5f;

    static void assertComponents(
        const Float_32 expectedX, const Float_32 expectedY, const v_f32_2 &actual, const Float_32 tolerance = 0.0f,
        const wchar_t *message = L"components"
    ) {
      Assert::AreEqual(expectedX, x(actual), tolerance, message, LINE_INFO());
      Assert::AreEqual(expectedY, y(actual), tolerance, message, LINE_INFO());
    }

    // x and y with the given upper lanes of the register, which no function may let into a result
    static v_f32_2 withUpper(const Float_32 x, const Float_32 y, const Float_32 z, const Float_32 w) {
      return v_f32_2(_mm_set_ps(w, z, y, x));
    }

    static v_f32_2 withNaNAbove(const Float_32 x, const Float_32 y) {
      return withUpper(x, y, NotANumber<Float_32>(), NotANumber<Float_32>());
    }

    TEST_METHOD(constructionStoreAndSwizzlePreserveSpecialValues) {
      const v_f32_2 given{NegativeZero<Float_32>(), Infinity<Float_32>()};
      Assert::IsTrue(std::signbit(x(given)) && x(given) == 0.0f, L"-0", LINE_INFO());
      Assert::AreEqual(Infinity<Float_32>(), y(given), L"inf", LINE_INFO());
      std::array<Float_32, 2> stored{};
      store(given, stored.data());
      Assert::IsTrue(std::signbit(stored[0]) && stored[1] == Infinity<Float_32>(), L"stored", LINE_INFO());
      const auto swapped = yx(given);
      Assert::AreEqual(Infinity<Float_32>(), x(swapped), L"yx x", LINE_INFO());
      Assert::IsTrue(std::signbit(y(swapped)), L"yx y", LINE_INFO());
      const v_f32_2 nan{NotANumber<Float_32>(), 1.0f};
      Assert::IsTrue(std::isnan(x(replaceY(nan, 2.0f))), L"replace keeps NaN", LINE_INFO());
    }

    TEST_METHOD(signAndNaNFunctionsSeeSpecialValues) {
      const auto negativeZero = opaque(v_f32_2(NegativeZero<Float_32>(), -Infinity<Float_32>()));
      Assert::AreEqual(Int_32{0b11}, isNegative(negativeZero), L"isNegative sees -0", LINE_INFO());
      const auto absolute = abs(negativeZero);
      Assert::IsFalse(std::signbit(x(absolute)), L"abs -0", LINE_INFO());
      Assert::AreEqual(Infinity<Float_32>(), y(absolute), L"abs -inf", LINE_INFO());
      const auto negated = -opaque(v_f32_2(0.0f, Infinity<Float_32>()));
      Assert::IsTrue(std::signbit(x(negated)) && y(negated) == -Infinity<Float_32>(), L"negation", LINE_INFO());
      Assert::IsFalse(
          anyTrue(isNaN(opaque(v_f32_2(Infinity<Float_32>(), -Infinity<Float_32>())))), L"isNaN of inf", LINE_INFO()
      );
    }

    TEST_METHOD(infinityPropagatesAndOrders) {
      const auto inf = opaque(v_f32_2(Infinity<Float_32>(), -Infinity<Float_32>()));
      const auto sum = inf + opaque(One<v_f32_2>());
      Assert::AreEqual(Infinity<Float_32>(), x(sum), L"inf + 1", LINE_INFO());
      Assert::AreEqual(-Infinity<Float_32>(), y(sum), L"-inf + 1", LINE_INFO());
      Assert::AreEqual(-Infinity<Float_32>(), min(inf), L"min", LINE_INFO());
      Assert::AreEqual(Infinity<Float_32>(), max(inf), L"max", LINE_INFO());
      Assert::IsTrue(allTrue(isNaN(inf - inf) | (inf - inf == Zero<v_f32_2>())), L"inf - inf", LINE_INFO());
    }

    TEST_METHOD(specialValuesInTheUpperLanesStayOutOfHorizontalResults) {
      const auto given = withUpper(1.0f, 2.0f, NotANumber<Float_32>(), Infinity<Float_32>());
      Assert::AreEqual(3.0f, horizontalSum(given), L"horizontalSum", LINE_INFO());
      Assert::AreEqual(5.0f, dot(given, given), L"dot", LINE_INFO());
      Assert::AreEqual(2.0f, max(given), L"max", LINE_INFO());
      Assert::IsTrue(allTrue(given == given), L"equality", LINE_INFO());
    }
  };
}
