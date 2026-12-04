#include "vectorization_tests.h"

#include <cmath>

namespace vectorization::test {
  TEST_CLASS(v_f32_2_FunctionsTest) {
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

    TEST_METHOD(computesMinAndMax) {
      assertComponents(1.0f, 2.0f, min(v_f32_2(1.0f, 4.0f), v_f32_2(3.0f, 2.0f)), 0.0f, L"min");
      assertComponents(3.0f, 4.0f, max(v_f32_2(1.0f, 4.0f), v_f32_2(3.0f, 2.0f)), 0.0f, L"max");
      Assert::AreEqual(1.0f, min(v_f32_2(3.0f, 1.0f)), L"min of the components", LINE_INFO());
      Assert::AreEqual(3.0f, max(v_f32_2(3.0f, 1.0f)), L"max of the components", LINE_INFO());
      assertComponents(1.0f, 1.0f, minv(v_f32_2(3.0f, 1.0f)), 0.0f, L"minv");
      assertComponents(3.0f, 3.0f, maxv(v_f32_2(3.0f, 1.0f)), 0.0f, L"maxv");
    }

    TEST_METHOD(horizontalFunctionsIgnoreTheUpperLanes) {
      const auto low = withUpper(4.0f, 3.0f, NegativeInfinity<Float_32>(), -9.0f);
      const auto high = withUpper(4.0f, 3.0f, Infinity<Float_32>(), 9.0f);
      Assert::AreEqual(3.0f, min(low), L"min", LINE_INFO());
      Assert::AreEqual(3.0f, min(withNaNAbove(4.0f, 3.0f)), L"min with NaN", LINE_INFO());
      Assert::AreEqual(4.0f, max(high), L"max", LINE_INFO());
      Assert::AreEqual(7.0f, horizontalSum(high), L"horizontalSum", LINE_INFO());
      Assert::AreEqual(25.0f, dot(high, withNaNAbove(4.0f, 3.0f)), L"dot", LINE_INFO());
      Assert::AreEqual(5.0f, length(withNaNAbove(4.0f, 3.0f)), L"length", LINE_INFO());
      Assert::AreEqual(0.2f, rlength(withNaNAbove(4.0f, 3.0f)), Tolerance, L"rlength", LINE_INFO());
      assertComponents(0.8f, 0.6f, normalize(withNaNAbove(4.0f, 3.0f)), Tolerance, L"normalize");
      Assert::AreEqual(5.0f, distance(withNaNAbove(1.0f, 1.0f), withNaNAbove(5.0f, 4.0f)), L"distance", LINE_INFO());
      assertComponents(5.0f, 5.0f, distancev(withNaNAbove(1.0f, 1.0f), high + v_f32_2(1.0f, 1.0f)), 0.0f, L"distancev");
      assertComponents(7.0f, 7.0f, horizontalSumv(high), 0.0f, L"horizontalSumv");
      assertComponents(25.0f, 25.0f, dotv(high, high), 0.0f, L"dotv");
      assertComponents(5.0f, 5.0f, lengthv(high), 0.0f, L"lengthv");
    }

    TEST_METHOD(reflects) {
      const v_f32_2 incident{Sin45<Float_32>(), -Sin45<Float_32>()};
      assertComponents(Sin45<Float_32>(), Sin45<Float_32>(), reflect(incident, v_f32_2(0.0f, 1.0f)), Tolerance);
    }

    TEST_METHOD(refractsByEta) {
      const v_f32_2 normal{0.0f, 1.0f};
      const v_f32_2 incident{Sin45<Float_32>(), -Sin45<Float_32>()};
      assertComponents(x(incident), y(incident), refractEta(incident, normal, v_f32_2(1.0f)), Tolerance, L"eta 1");
      const auto bent = refractEta(incident, normal, v_f32_2(0.5f));
      Assert::IsTrue(std::abs(x(bent)) < std::abs(x(incident)), L"towards the normal", LINE_INFO());
      assertComponents(0.0f, 0.0f, refractEta(incident, normal, v_f32_2(2.0f)), 0.0f, L"total internal reflection");
      const auto above = withNaNAbove(Sin45<Float_32>(), -Sin45<Float_32>());
      assertComponents(x(incident), y(incident), refractEta(above, normal, v_f32_2(1.0f)), Tolerance, L"upper lanes");
    }

    TEST_METHOD(refractTakesTheRatioForEnteringFromXAndForLeavingFromYAndFollowsTheCulling) {
      const v_f32_2 normal{0.0f, 1.0f};
      const v_f32_2 eta{0.5f, 2.0f};
      const v_f32_2 entering{Sin45<Float_32>(), -Sin45<Float_32>()};
      const v_f32_2 leaving{0.2f, 0.98f};
      const auto expectedEntering = refractEta(entering, normal, v_f32_2(0.5f));
      const auto expectedLeaving = refractEta(leaving, -normal, v_f32_2(2.0f));
      assertComponents(
          x(expectedEntering), y(expectedEntering), refract(entering, normal, eta), Tolerance, L"entering"
      );
      assertComponents(x(expectedLeaving), y(expectedLeaving), refract(leaving, normal, eta), Tolerance, L"leaving");
      const v_f32_2::VectorBoolType front{-1, 0};
      const v_f32_2::VectorBoolType back{0, -1};
      assertComponents(
          x(expectedEntering), y(expectedEntering), refract(front, entering, normal, eta), Tolerance, L"front"
      );
      assertComponents(x(expectedLeaving), y(expectedLeaving), refract(back, leaving, normal, eta), Tolerance, L"back");
      assertComponents(
          x(expectedEntering), y(expectedEntering), refract(v_f32_2::VectorBoolType{}, entering, normal, eta),
          Tolerance, L"no culling"
      );
    }

    TEST_METHOD(mixesAndComputesTheMultiplyAddFamily) {
      const v_f32_2 a{1.0f, 2.0f};
      const v_f32_2 b{3.0f, 4.0f};
      const v_f32_2 c{0.5f, 0.25f};
      assertComponents(2.0f, 3.0f, mix(a, b, 0.5f), 0.0f, L"mix by scalar");
      assertComponents(2.0f, 2.5f, mix(a, b, c), 0.0f, L"mix by vector");
      assertComponents(3.5f, 8.25f, multiplyAdd(a, b, c), 0.0f, L"multiplyAdd");
      assertComponents(2.5f, 7.75f, multiplySub(a, b, c), 0.0f, L"multiplySub");
      assertComponents(2.5f, 8.25f, multiplyAddSub(a, b, c), 0.0f, L"multiplyAddSub");
      assertComponents(3.5f, 7.75f, multiplySubAdd(a, b, c), 0.0f, L"multiplySubAdd");
      assertComponents(-2.5f, -7.75f, negativeMultiplyAdd(a, b, c), 0.0f, L"negativeMultiplyAdd");
      assertComponents(-3.5f, -8.25f, negativeMultiplySub(a, b, c), 0.0f, L"negativeMultiplySub");
      assertComponents(-2.0f, 6.0f, addSubtract(a, b), 0.0f, L"addSubtract");
    }

    TEST_METHOD(isNegativeAndIsNaNSeeTwoComponents) {
      Assert::AreEqual(Int_32{0b10}, isNegative(withUpper(1.0f, -2.0f, -3.0f, -4.0f)), L"isNegative", LINE_INFO());
      Assert::AreEqual(Int_32{0}, isNegative(withUpper(1.0f, 2.0f, -3.0f, -4.0f)), L"isNegative upper", LINE_INFO());
      const auto nan = isNaN(withUpper(NotANumber<Float_32>(), 1.0f, NotANumber<Float_32>(), 0.0f));
      Assert::AreEqual(-1, x(nan), L"isNaN x", LINE_INFO());
      Assert::AreEqual(0, y(nan), L"isNaN y", LINE_INFO());
      Assert::IsFalse(anyTrue(isNaN(withNaNAbove(1.0f, 2.0f))), L"isNaN upper", LINE_INFO());
      Assert::IsTrue(
          allTrue(isNaN(withNaNAbove(1.0f, NotANumber<Float_32>()), v_f32_2(NotANumber<Float_32>(), 1.0f))),
          L"isNaN of two", LINE_INFO()
      );
    }

    TEST_METHOD(computesTheLaneWiseFunctions) {
      const v_f32_2 given{4.0f, 0.25f};
      assertComponents(16.0f, 0.0625f, sqr(given), 0.0f, L"sqr");
      assertComponents(2.0f, 0.5f, sqrt(given), 0.0f, L"sqrt");
      assertComponents(0.25f, 4.0f, reciprocal(given), 1e-3f, L"reciprocal");
      assertComponents(0.5f, 2.0f, rsqrt(given), 1e-3f, L"rsqrt");
      const v_f32_2 fractional{1.25f, -1.75f};
      assertComponents(2.0f, -1.0f, ceil(fractional), 0.0f, L"ceil");
      assertComponents(1.0f, -2.0f, floor(fractional), 0.0f, L"floor");
      assertComponents(1.0f, -2.0f, round(fractional), 0.0f, L"round");
      assertComponents(0.25f, 0.25f, fract(fractional), 0.0f, L"fract");
      assertComponents(1.0f, 1.25f, modulo(v_f32_2(7.0f, -1.75f), v_f32_2(3.0f, 3.0f)), 0.0f, L"modulo floors");
      assertComponents(1.25f, 1.75f, abs(fractional), 0.0f, L"abs");
      assertComponents(1.0f, -1.5f, clamp(fractional, v_f32_2(-1.5f), v_f32_2(1.0f)), 0.0f, L"clamp");
    }

    TEST_METHOD(computesArgminAndArgmax) {
      Assert::AreEqual(VectorIndices::Y, argmin(v_f32_2(3.0f, 1.0f)), L"argmin", LINE_INFO());
      Assert::AreEqual(VectorIndices::X, argmax(v_f32_2(3.0f, 1.0f)), L"argmax", LINE_INFO());
      Assert::AreEqual(VectorIndices::Y, argmin(v_f32_2(2.0f, 2.0f)), L"argmin of equal ones", LINE_INFO());
      Assert::AreEqual(VectorIndices::Y, argmax(v_f32_2(2.0f, 2.0f)), L"argmax of equal ones", LINE_INFO());
      Assert::AreEqual(VectorIndices::X, argmin(withUpper(1.0f, 3.0f, -5.0f, 1.0f)), L"argmin upper", LINE_INFO());
      Assert::AreEqual(VectorIndices::Y, argmax(withUpper(1.0f, 3.0f, 5.0f, 3.0f)), L"argmax upper", LINE_INFO());
    }

    TEST_METHOD(evaluatesTruthBySignBitsOfTwoComponents) {
      Assert::IsTrue(allTrue(withUpper(-1.0f, -2.0f, 1.0f, 1.0f)), L"allTrue", LINE_INFO());
      Assert::IsFalse(anyFalse(withUpper(-1.0f, -2.0f, 1.0f, 1.0f)), L"anyFalse", LINE_INFO());
      Assert::IsTrue(allFalse(withUpper(1.0f, 2.0f, -1.0f, -1.0f)), L"allFalse", LINE_INFO());
      Assert::IsFalse(anyTrue(withUpper(1.0f, 2.0f, -1.0f, -1.0f)), L"anyTrue", LINE_INFO());
      Assert::IsTrue(anyTrue(v_f32_2(1.0f, -2.0f)), L"anyTrue of one", LINE_INFO());
      Assert::IsTrue(anyFalse(v_f32_2(1.0f, -2.0f)), L"anyFalse of one", LINE_INFO());
    }

    TEST_METHOD(comparisonsEvaluateOverTwoLanesDespiteNaNInTheUpperOnes) {
      const auto a = withNaNAbove(1.0f, 2.0f);
      const auto b = withNaNAbove(1.0f, 2.0f);
      const auto c = withUpper(1.0f, 3.0f, 0.0f, 0.0f);
      Assert::IsTrue(allTrue(a == b), L"equal vectors", LINE_INFO());
      Assert::IsFalse(anyTrue(a != b), L"equal vectors differ", LINE_INFO());
      Assert::IsFalse(allTrue(a == c), L"different y", LINE_INFO());
      Assert::IsTrue(anyTrue(a != c), L"different y", LINE_INFO());
      Assert::IsTrue(allFalse(a > c), L"nothing greater", LINE_INFO());
      Assert::IsTrue(allTrue(a <= c), L"all less or equal", LINE_INFO());
      Assert::IsTrue(allTrue(a >= b), L"all greater or equal", LINE_INFO());
      Assert::IsTrue(anyTrue(a < c), L"y less", LINE_INFO());
    }
  };
}
