#include "vectorization_tests.h"

namespace vectorization::test {
  TEST_CLASS(v_f32_3_FunctionsTest) {
  public:
    static constexpr Float_32 Tolerance = 1e-5f;

    // The three components with NaN in the fourth lane of the register, which no function may let into a result.
    static v_f32_3 withNaNInFourthLane(const Float_32 x, const Float_32 y, const Float_32 z) {
      return v_f32_3(_mm_set_ps(NotANumber<Float_32>(), z, y, x));
    }

    static v_f32_3 withInfinityInFourthLane(const Float_32 x, const Float_32 y, const Float_32 z) {
      return v_f32_3(_mm_set_ps(Infinity<Float_32>(), z, y, x));
    }

    static v_f32_3 withNegativeInfinityInFourthLane(const Float_32 x, const Float_32 y, const Float_32 z) {
      return v_f32_3(_mm_set_ps(NegativeInfinity<Float_32>(), z, y, x));
    }

    static void assertComponents(
        const Float_32 expectedX, const Float_32 expectedY, const Float_32 expectedZ, const v_f32_3 &actual,
        const Float_32 tolerance = 0.0f
    ) {
      Assert::AreEqual(expectedX, x(actual), tolerance, L"X mismatch", LINE_INFO());
      Assert::AreEqual(expectedY, y(actual), tolerance, L"Y mismatch", LINE_INFO());
      Assert::AreEqual(expectedZ, z(actual), tolerance, L"Z mismatch", LINE_INFO());
    }

    TEST_METHOD(computesMin) {
      assertComponents(1.0f, 2.0f, 2.0f, min(v_f32_3(1.0f, 4.0f, 2.0f), v_f32_3(3.0f, 2.0f, 6.0f)));
      Assert::AreEqual(1.0f, min(v_f32_3(3.0f, 1.0f, 5.0f)));
      Assert::AreEqual(2.0f, min(v_f32_3(4.0f, 3.0f, 2.0f)));
      assertComponents(1.0f, 1.0f, 1.0f, minv(v_f32_3(3.0f, 1.0f, 5.0f)));
    }

    TEST_METHOD(minIgnoresTheFourthLane) {
      Assert::AreEqual(2.0f, min(withNaNInFourthLane(4.0f, 2.0f, 3.0f)));
      Assert::AreEqual(2.0f, min(withNegativeInfinityInFourthLane(4.0f, 2.0f, 3.0f)));
      Assert::AreEqual(2.0f, min(v_f32_3(_mm_set_ps(0.0f, 3.0f, 2.0f, 4.0f))));
      assertComponents(2.0f, 2.0f, 2.0f, minv(withNaNInFourthLane(4.0f, 2.0f, 3.0f)));
    }

    TEST_METHOD(computesMax) {
      assertComponents(3.0f, 4.0f, 6.0f, max(v_f32_3(1.0f, 4.0f, 2.0f), v_f32_3(3.0f, 2.0f, 6.0f)));
      Assert::AreEqual(5.0f, max(v_f32_3(3.0f, 1.0f, 5.0f)));
      Assert::AreEqual(4.0f, max(v_f32_3(4.0f, 3.0f, 2.0f)));
      assertComponents(5.0f, 5.0f, 5.0f, maxv(v_f32_3(3.0f, 1.0f, 5.0f)));
    }

    TEST_METHOD(maxIgnoresTheFourthLane) {
      Assert::AreEqual(4.0f, max(withNaNInFourthLane(4.0f, 2.0f, 3.0f)));
      Assert::AreEqual(4.0f, max(withInfinityInFourthLane(4.0f, 2.0f, 3.0f)));
      assertComponents(4.0f, 4.0f, 4.0f, maxv(withNaNInFourthLane(4.0f, 2.0f, 3.0f)));
    }

    TEST_METHOD(computesHorizontalSum) {
      Assert::AreEqual(6.0f, horizontalSum(v_f32_3(1.0f, 2.0f, 3.0f)));
      assertComponents(6.0f, 6.0f, 6.0f, horizontalSumv(v_f32_3(1.0f, 2.0f, 3.0f)));
    }

    TEST_METHOD(horizontalSumIgnoresTheFourthLane) {
      Assert::AreEqual(6.0f, horizontalSum(withNaNInFourthLane(1.0f, 2.0f, 3.0f)));
      Assert::AreEqual(6.0f, horizontalSum(withInfinityInFourthLane(1.0f, 2.0f, 3.0f)));
      assertComponents(6.0f, 6.0f, 6.0f, horizontalSumv(withNaNInFourthLane(1.0f, 2.0f, 3.0f)));
    }

    TEST_METHOD(computesDot) {
      const v_f32_3 a{1.0f, 2.0f, 3.0f};
      const v_f32_3 b{4.0f, -5.0f, 6.0f};
      Assert::AreEqual(12.0f, dot(a, b));
      assertComponents(12.0f, 12.0f, 12.0f, dotv(a, b));
    }

    TEST_METHOD(dotIgnoresTheFourthLane) {
      const auto a = withNaNInFourthLane(1.0f, 2.0f, 3.0f);
      const auto b = withInfinityInFourthLane(4.0f, -5.0f, 6.0f);
      Assert::AreEqual(12.0f, dot(a, b));
      Assert::AreEqual(12.0f, dot(b, a));
      assertComponents(12.0f, 12.0f, 12.0f, dotv(a, b));
    }

    TEST_METHOD(computesLengthAndReciprocalLength) {
      const v_f32_3 v{2.0f, 3.0f, 6.0f};
      Assert::AreEqual(7.0f, length(v));
      assertComponents(7.0f, 7.0f, 7.0f, lengthv(v));
      Assert::AreEqual(1.0f / 7.0f, rlength(v), 1e-3f);
      assertComponents(1.0f / 7.0f, 1.0f / 7.0f, 1.0f / 7.0f, rlengthv(v), 1e-3f);
    }

    TEST_METHOD(lengthIgnoresTheFourthLane) {
      Assert::AreEqual(7.0f, length(withNaNInFourthLane(2.0f, 3.0f, 6.0f)));
      Assert::AreEqual(7.0f, length(withInfinityInFourthLane(2.0f, 3.0f, 6.0f)));
      Assert::AreEqual(1.0f / 7.0f, rlength(withNaNInFourthLane(2.0f, 3.0f, 6.0f)), 1e-3f);
      assertComponents(7.0f, 7.0f, 7.0f, lengthv(withNaNInFourthLane(2.0f, 3.0f, 6.0f)));
    }

    TEST_METHOD(normalizes) {
      const auto actual = normalize(v_f32_3(2.0f, 3.0f, 6.0f));
      assertComponents(2.0f / 7.0f, 3.0f / 7.0f, 6.0f / 7.0f, actual, Tolerance);
      Assert::AreEqual(1.0f, length(actual), Tolerance);
    }

    TEST_METHOD(normalizeIgnoresTheFourthLane) {
      const auto expected = normalize(v_f32_3(2.0f, 3.0f, 6.0f));
      assertComponents(x(expected), y(expected), z(expected), normalize(withNaNInFourthLane(2.0f, 3.0f, 6.0f)));
      assertComponents(
          x(expected), y(expected), z(expected), normalize(withInfinityInFourthLane(2.0f, 3.0f, 6.0f))
      );
    }

    TEST_METHOD(computesDistance) {
      const v_f32_3 a{1.0f, 2.0f, 3.0f};
      const v_f32_3 b{3.0f, 5.0f, 9.0f};
      Assert::AreEqual(7.0f, distance(a, b));
      Assert::AreEqual(7.0f, distance(b, a));
      assertComponents(7.0f, 7.0f, 7.0f, distancev(a, b));
      Assert::AreEqual(
          7.0f, distance(withNaNInFourthLane(1.0f, 2.0f, 3.0f), withInfinityInFourthLane(3.0f, 5.0f, 9.0f))
      );
    }

    TEST_METHOD(reflects) {
      const v_f32_3 incident{1.0f, -1.0f, 0.0f};
      const v_f32_3 normal{0.0f, 1.0f, 0.0f};
      assertComponents(1.0f, 1.0f, 0.0f, reflect(incident, normal));
      assertComponents(1.0f, 1.0f, 0.0f, reflect(incident, normal, dotv(normal, incident)));
      assertComponents(
          1.0f, 1.0f, 0.0f,
          reflect(withNaNInFourthLane(1.0f, -1.0f, 0.0f), withInfinityInFourthLane(0.0f, 1.0f, 0.0f))
      );
    }

    TEST_METHOD(refractEtaOfOneKeepsTheDirection) {
      const auto incident = normalize(v_f32_3(1.0f, -1.0f, 0.5f));
      const v_f32_3 normal{0.0f, 1.0f, 0.0f};
      const auto actual = refractEta(incident, normal, One<v_f32_3>());
      assertComponents(x(incident), y(incident), z(incident), actual, Tolerance);
    }

    TEST_METHOD(refractEtaBendsTowardsTheNormal) {
      const auto incident = normalize(v_f32_3(1.0f, -1.0f, 0.0f));
      const v_f32_3 normal{0.0f, 1.0f, 0.0f};
      const Float_32 eta = 1.0f / 1.5f;
      const auto actual = refractEta(incident, normal, v_f32_3(eta));
      // Snell: sin(t) = eta * sin(i)
      const Float_32 sinT = eta * x(incident);
      assertComponents(sinT, -std::sqrt(1.0f - sinT * sinT), 0.0f, actual, Tolerance);
      Assert::AreEqual(1.0f, length(actual), Tolerance);
    }

    TEST_METHOD(refractEtaReturnsZeroOnTotalInternalReflection) {
      const auto incident = normalize(v_f32_3(1.0f, -0.1f, 0.0f));
      const v_f32_3 normal{0.0f, 1.0f, 0.0f};
      assertComponents(0.0f, 0.0f, 0.0f, refractEta(incident, normal, v_f32_3(1.5f)));
    }

    TEST_METHOD(refractEtaIgnoresTheFourthLane) {
      const Float_32 eta = 1.0f / 1.5f;
      const auto expected =
          refractEta(normalize(v_f32_3(1.0f, -1.0f, 0.0f)), v_f32_3(0.0f, 1.0f, 0.0f), v_f32_3(eta));
      // a negative fourth lane of 1 - sin^2 must not count as total internal reflection
      const auto actual = refractEta(
          normalize(withNaNInFourthLane(1.0f, -1.0f, 0.0f)), withInfinityInFourthLane(0.0f, 1.0f, 0.0f),
          withInfinityInFourthLane(eta, eta, eta)
      );
      assertComponents(x(expected), y(expected), z(expected), actual);
    }

    TEST_METHOD(refractTakesTheRatioForEnteringFromXAndForLeavingFromY) {
      const v_f32_3 normal{0.0f, 1.0f, 0.0f};
      const Float_32 enter = 1.0f / 1.5f;
      const Float_32 leave = 1.5f;
      const v_f32_3 eta{enter, leave};

      const auto entering = normalize(v_f32_3(1.0f, -1.0f, 0.0f));
      const auto expectedEntering = refractEta(entering, normal, v_f32_3(enter));
      assertComponents(
          x(expectedEntering), y(expectedEntering), z(expectedEntering), refract(entering, normal, eta), Tolerance
      );

      const auto leaving = normalize(v_f32_3(0.2f, 1.0f, 0.0f));
      const auto expectedLeaving = refractEta(leaving, -normal, v_f32_3(leave));
      assertComponents(
          x(expectedLeaving), y(expectedLeaving), z(expectedLeaving), refract(leaving, normal, eta), Tolerance
      );
    }

    TEST_METHOD(refractFollowsTheCullingOrientation) {
      const v_f32_3 normal{0.0f, 1.0f, 0.0f};
      const Float_32 enter = 1.0f / 1.5f;
      const Float_32 leave = 1.5f;
      const v_f32_3 eta{enter, leave};
      const auto entering = normalize(v_f32_3(1.0f, -1.0f, 0.0f));
      const auto leaving = normalize(v_f32_3(0.2f, 1.0f, 0.0f));
      const auto expectedEntering = refractEta(entering, normal, v_f32_3(enter));
      const auto expectedLeaving = refractEta(leaving, -normal, v_f32_3(leave));

      const v_f32_3::VectorBoolType front{-1, 0, 0};
      const v_f32_3::VectorBoolType back{0, -1, 0};
      const v_f32_3::VectorBoolType none{0, 0, 0};
      assertComponents(
          x(expectedEntering), y(expectedEntering), z(expectedEntering), refract(front, entering, normal, eta),
          Tolerance
      );
      assertComponents(
          x(expectedLeaving), y(expectedLeaving), z(expectedLeaving), refract(back, leaving, normal, eta), Tolerance
      );
      assertComponents(
          x(expectedEntering), y(expectedEntering), z(expectedEntering), refract(none, entering, normal, eta),
          Tolerance
      );
      assertComponents(
          x(expectedLeaving), y(expectedLeaving), z(expectedLeaving),
          refract(none, leaving, normal, dotv(normal, leaving), eta), Tolerance
      );
    }

    TEST_METHOD(mixes) {
      const v_f32_3 a{0.0f, 10.0f, -4.0f};
      const v_f32_3 b{4.0f, 20.0f, 4.0f};
      assertComponents(1.0f, 12.5f, -2.0f, mix(a, b, 0.25f), Tolerance);
      assertComponents(0.0f, 15.0f, 4.0f, mix(a, b, v_f32_3(0.0f, 0.5f, 1.0f)), Tolerance);
    }

    TEST_METHOD(computesTheMultiplyAddFamily) {
      const v_f32_3 a{1.0f, 2.0f, 3.0f};
      const v_f32_3 b{4.0f, 3.0f, 2.0f};
      const v_f32_3 c{10.0f, 20.0f, 30.0f};
      assertComponents(14.0f, 26.0f, 36.0f, multiplyAdd(a, b, c));
      assertComponents(-6.0f, -14.0f, -24.0f, multiplySub(a, b, c));
      assertComponents(6.0f, 14.0f, 24.0f, negativeMultiplyAdd(a, b, c));
      assertComponents(-14.0f, -26.0f, -36.0f, negativeMultiplySub(a, b, c));
      // alternating: subtracts in x and z, adds in y; multiplySubAdd is the reverse
      assertComponents(-6.0f, 26.0f, -24.0f, multiplyAddSub(a, b, c));
      assertComponents(14.0f, -14.0f, 36.0f, multiplySubAdd(a, b, c));
    }

    TEST_METHOD(addSubtractAlternates) {
      const v_f32_3 a{10.0f, 20.0f, 30.0f};
      const v_f32_3 b{1.0f, 2.0f, 3.0f};
      assertComponents(9.0f, 22.0f, 27.0f, addSubtract(a, b));
    }

    TEST_METHOD(isNegativeReturnsOneBitPerComponent) {
      Assert::AreEqual(0, isNegative(v_f32_3(1.0f, 2.0f, 3.0f)));
      Assert::AreEqual(static_cast<Int_32>(VectorBits::X), isNegative(v_f32_3(-1.0f, 2.0f, 3.0f)));
      Assert::AreEqual(static_cast<Int_32>(VectorBits::Y | VectorBits::Z), isNegative(v_f32_3(1.0f, -2.0f, -3.0f)));
      Assert::AreEqual(
          static_cast<Int_32>(VectorBits::X | VectorBits::Y | VectorBits::Z), isNegative(v_f32_3(-1.0f, -2.0f, -3.0f))
      );
    }

    TEST_METHOD(isNegativeIgnoresTheFourthLane) {
      Assert::AreEqual(0, isNegative(withNegativeInfinityInFourthLane(1.0f, 2.0f, 3.0f)));
      Assert::AreEqual(0, isNegative(v_f32_3(_mm_set_ps(-1.0f, 3.0f, 2.0f, 1.0f))));
      const auto negativeZ = opaque(v_f32_3{_mm_set_ps(-NotANumber<Float_32>(), -3.0f, 2.0f, 1.0f)});
      Assert::AreEqual(static_cast<Int_32>(VectorBits::Z), isNegative(negativeZ));
    }

    TEST_METHOD(isNaNMarksTheNaNComponents) {
      const auto given = opaque(v_f32_3{1.0f, NotANumber<Float_32>(), 3.0f});
      const auto mask = isNaN(given);
      Assert::AreEqual(0, x(mask));
      Assert::AreEqual(-1, y(mask));
      Assert::AreEqual(0, z(mask));
      Assert::IsTrue(anyTrue(mask));
      Assert::IsFalse(anyTrue(isNaN(withNaNInFourthLane(1.0f, 2.0f, 3.0f))), L"fourth lane counted", LINE_INFO());

      const auto either = isNaN(given, opaque(v_f32_3(NotANumber<Float_32>(), 2.0f, 3.0f)));
      Assert::AreEqual(-1, x(either));
      Assert::AreEqual(-1, y(either));
      Assert::AreEqual(0, z(either));
    }

    TEST_METHOD(computesSquareAndRoots) {
      const v_f32_3 v{4.0f, 9.0f, 16.0f};
      assertComponents(16.0f, 81.0f, 256.0f, sqr(v));
      assertComponents(2.0f, 3.0f, 4.0f, sqrt(v));
      assertComponents(0.25f, 1.0f / 9.0f, 0.0625f, reciprocal(v), 1e-3f);
      assertComponents(0.5f, 1.0f / 3.0f, 0.25f, rsqrt(v), 1e-3f);
    }

    TEST_METHOD(rounds) {
      const v_f32_3 v{1.25f, -1.25f, 2.75f};
      assertComponents(2.0f, -1.0f, 3.0f, ceil(v));
      assertComponents(1.0f, -2.0f, 2.0f, floor(v));
      assertComponents(1.0f, -1.0f, 3.0f, round(v));
      assertComponents(0.25f, 0.75f, 0.75f, fract(v));
    }

    TEST_METHOD(moduloFloors) {
      const v_f32_3 a{5.5f, -1.0f, 7.0f};
      const v_f32_3 b{2.0f, 3.0f, -4.0f};
      // the result has the sign of b
      assertComponents(1.5f, 2.0f, -1.0f, modulo(a, b), Tolerance);
    }

    TEST_METHOD(computesAbs) {
      const auto v = opaque(v_f32_3(-1.0f, 2.0f, -0.0f));
      assertComponents(1.0f, 2.0f, 0.0f, abs(v));
      Assert::AreEqual(0, isNegative(abs(v)));
    }

    TEST_METHOD(clamps) {
      const v_f32_3 v{-5.0f, 0.5f, 5.0f};
      assertComponents(-1.0f, 0.5f, 2.0f, clamp(v, v_f32_3(-1.0f), v_f32_3(2.0f)));
    }

    TEST_METHOD(computesCross) {
      assertComponents(0.0f, 0.0f, 1.0f, cross(OneX<v_f32_3>(), OneY<v_f32_3>()));
      assertComponents(1.0f, 0.0f, 0.0f, cross(OneY<v_f32_3>(), OneZ<v_f32_3>()));
      assertComponents(0.0f, 1.0f, 0.0f, cross(OneZ<v_f32_3>(), OneX<v_f32_3>()));
      assertComponents(0.0f, 0.0f, -1.0f, cross(OneY<v_f32_3>(), OneX<v_f32_3>()));

      const v_f32_3 a{1.0f, 2.0f, 3.0f};
      const v_f32_3 b{4.0f, 5.0f, 6.0f};
      assertComponents(-3.0f, 6.0f, -3.0f, cross(a, b));
      assertComponents(
          -3.0f, 6.0f, -3.0f, cross(withNaNInFourthLane(1.0f, 2.0f, 3.0f), withInfinityInFourthLane(4.0f, 5.0f, 6.0f))
      );
    }

    TEST_METHOD(computesArgminAndArgmax) {
      Assert::AreEqual(VectorIndices::X, argmin(v_f32_3(1.0f, 2.0f, 3.0f)));
      Assert::AreEqual(VectorIndices::Y, argmin(v_f32_3(2.0f, 1.0f, 3.0f)));
      Assert::AreEqual(VectorIndices::Z, argmin(v_f32_3(2.0f, 3.0f, 1.0f)));
      Assert::AreEqual(VectorIndices::X, argmax(v_f32_3(3.0f, 2.0f, 1.0f)));
      Assert::AreEqual(VectorIndices::Y, argmax(v_f32_3(2.0f, 3.0f, 1.0f)));
      Assert::AreEqual(VectorIndices::Z, argmax(v_f32_3(1.0f, 2.0f, 3.0f)));
    }

    TEST_METHOD(argminAndArgmaxReturnTheHighestIndexAmongEqualExtrema) {
      Assert::AreEqual(VectorIndices::Z, argmin(v_f32_3(1.0f, 1.0f, 1.0f)));
      Assert::AreEqual(VectorIndices::Y, argmin(v_f32_3(1.0f, 1.0f, 2.0f)));
      Assert::AreEqual(VectorIndices::Z, argmin(v_f32_3(1.0f, 2.0f, 1.0f)));
      Assert::AreEqual(VectorIndices::Z, argmax(v_f32_3(1.0f, 1.0f, 1.0f)));
      Assert::AreEqual(VectorIndices::Y, argmax(v_f32_3(2.0f, 2.0f, 1.0f)));
      Assert::AreEqual(VectorIndices::Z, argmax(v_f32_3(2.0f, 1.0f, 2.0f)));
    }

    TEST_METHOD(argminAndArgmaxIgnoreTheFourthLane) {
      Assert::AreEqual(VectorIndices::Y, argmin(withNaNInFourthLane(2.0f, 1.0f, 3.0f)));
      Assert::AreEqual(VectorIndices::Y, argmin(withNegativeInfinityInFourthLane(2.0f, 1.0f, 3.0f)));
      Assert::AreEqual(VectorIndices::X, argmin(withNegativeInfinityInFourthLane(1.0f, 2.0f, 3.0f)));
      Assert::AreEqual(VectorIndices::Y, argmax(withNaNInFourthLane(2.0f, 3.0f, 1.0f)));
      Assert::AreEqual(VectorIndices::Y, argmax(withInfinityInFourthLane(2.0f, 3.0f, 1.0f)));
      Assert::AreEqual(VectorIndices::X, argmax(withInfinityInFourthLane(3.0f, 2.0f, 1.0f)));
    }

    TEST_METHOD(evaluatesTruthBySignBits) {
      const v_f32_3 none{1.0f, 2.0f, 3.0f};
      const v_f32_3 some{1.0f, -2.0f, 3.0f};
      const v_f32_3 all{-1.0f, -2.0f, -3.0f};

      Assert::IsFalse(anyTrue(none));
      Assert::IsTrue(anyTrue(some));
      Assert::IsTrue(anyTrue(all));

      Assert::IsTrue(anyFalse(none));
      Assert::IsTrue(anyFalse(some));
      Assert::IsFalse(anyFalse(all));

      Assert::IsFalse(allTrue(none));
      Assert::IsFalse(allTrue(some));
      Assert::IsTrue(allTrue(all));

      Assert::IsTrue(allFalse(none));
      Assert::IsFalse(allFalse(some));
      Assert::IsFalse(allFalse(all));
    }

    TEST_METHOD(truthIgnoresTheFourthLane) {
      // fourth lane positive: must not make "all" false
      const auto allWithPositive = withInfinityInFourthLane(-1.0f, -2.0f, -3.0f);
      Assert::IsTrue(allTrue(allWithPositive));
      Assert::IsFalse(anyFalse(allWithPositive));

      // fourth lane negative (sign bit set): must not make "any" true
      const auto noneWithNegative = withNegativeInfinityInFourthLane(1.0f, 2.0f, 3.0f);
      Assert::IsFalse(anyTrue(noneWithNegative));
      Assert::IsTrue(allFalse(noneWithNegative));

      const v_f32_3 noneWithNegativeNaN{_mm_set_ps(-NotANumber<Float_32>(), 3.0f, 2.0f, 1.0f)};
      Assert::IsFalse(anyTrue(noneWithNegativeNaN));
      Assert::IsTrue(allFalse(noneWithNegativeNaN));
      Assert::IsTrue(anyFalse(noneWithNegativeNaN));
      Assert::IsFalse(allTrue(noneWithNegativeNaN));
    }

    TEST_METHOD(comparisonsEvaluateOverThreeLanesDespiteNaNInTheFourth) {
      const auto a = withNaNInFourthLane(1.0f, 2.0f, 3.0f);
      const auto b = withNaNInFourthLane(1.0f, 2.0f, 3.0f);
      const auto c = withNaNInFourthLane(1.0f, 2.0f, 4.0f);

      Assert::IsTrue(allTrue(a == b), L"equal vectors", LINE_INFO());
      Assert::IsFalse(anyTrue(a != b), L"equal vectors differ", LINE_INFO());
      Assert::IsFalse(allTrue(a == c), L"different z", LINE_INFO());
      Assert::IsTrue(anyTrue(a != c), L"different z", LINE_INFO());
      Assert::IsTrue(anyFalse(a == c), L"different z", LINE_INFO());
      Assert::IsTrue(allFalse(a > c), L"nothing greater", LINE_INFO());
      Assert::IsTrue(allTrue(a <= c), L"all less or equal", LINE_INFO());
      Assert::IsTrue(allTrue(a >= b), L"all greater or equal", LINE_INFO());
      Assert::IsTrue(anyTrue(a < c), L"z less", LINE_INFO());
    }
  };
}
