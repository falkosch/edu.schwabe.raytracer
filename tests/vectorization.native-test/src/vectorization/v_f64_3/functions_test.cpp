#include "vectorization_tests.h"

namespace vectorization::test {
  TEST_CLASS(v_f64_3_FunctionsTest) {
  public:
    static constexpr Float_64 Tolerance = 1e-5;

    // The three components with NaN in the fourth lane of the register, which no function may let into a result.
    static v_f64_3 withNaNInFourthLane(const Float_64 x, const Float_64 y, const Float_64 z) {
      return v_f64_3(v_f64_4(x, y, z, NotANumber<Float_64>()).components);
    }

    static v_f64_3 withInfinityInFourthLane(const Float_64 x, const Float_64 y, const Float_64 z) {
      return v_f64_3(v_f64_4(x, y, z, Infinity<Float_64>()).components);
    }

    static v_f64_3 withNegativeInfinityInFourthLane(const Float_64 x, const Float_64 y, const Float_64 z) {
      return v_f64_3(v_f64_4(x, y, z, NegativeInfinity<Float_64>()).components);
    }

    static void assertComponents(
        const Float_64 expectedX, const Float_64 expectedY, const Float_64 expectedZ, const v_f64_3 &actual,
        const Float_64 tolerance = 0.0
    ) {
      Assert::AreEqual(expectedX, x(actual), tolerance, L"X mismatch", LINE_INFO());
      Assert::AreEqual(expectedY, y(actual), tolerance, L"Y mismatch", LINE_INFO());
      Assert::AreEqual(expectedZ, z(actual), tolerance, L"Z mismatch", LINE_INFO());
    }

    TEST_METHOD(computesMin) {
      assertComponents(1.0, 2.0, 2.0, min(v_f64_3(1.0, 4.0, 2.0), v_f64_3(3.0, 2.0, 6.0)));
      Assert::AreEqual(1.0, min(v_f64_3(3.0, 1.0, 5.0)));
      Assert::AreEqual(2.0, min(v_f64_3(4.0, 3.0, 2.0)));
      assertComponents(1.0, 1.0, 1.0, minv(v_f64_3(3.0, 1.0, 5.0)));
    }

    TEST_METHOD(minIgnoresTheFourthLane) {
      Assert::AreEqual(2.0, min(withNaNInFourthLane(4.0, 2.0, 3.0)));
      Assert::AreEqual(2.0, min(withNegativeInfinityInFourthLane(4.0, 2.0, 3.0)));
      Assert::AreEqual(2.0, min(v_f64_3(v_f64_4(4.0, 2.0, 3.0, 0.0).components)));
      assertComponents(2.0, 2.0, 2.0, minv(withNaNInFourthLane(4.0, 2.0, 3.0)));
    }

    TEST_METHOD(computesMax) {
      assertComponents(3.0, 4.0, 6.0, max(v_f64_3(1.0, 4.0, 2.0), v_f64_3(3.0, 2.0, 6.0)));
      Assert::AreEqual(5.0, max(v_f64_3(3.0, 1.0, 5.0)));
      Assert::AreEqual(4.0, max(v_f64_3(4.0, 3.0, 2.0)));
      assertComponents(5.0, 5.0, 5.0, maxv(v_f64_3(3.0, 1.0, 5.0)));
    }

    TEST_METHOD(maxIgnoresTheFourthLane) {
      Assert::AreEqual(4.0, max(withNaNInFourthLane(4.0, 2.0, 3.0)));
      Assert::AreEqual(4.0, max(withInfinityInFourthLane(4.0, 2.0, 3.0)));
      assertComponents(4.0, 4.0, 4.0, maxv(withNaNInFourthLane(4.0, 2.0, 3.0)));
    }

    TEST_METHOD(computesHorizontalSum) {
      Assert::AreEqual(6.0, horizontalSum(v_f64_3(1.0, 2.0, 3.0)));
      assertComponents(6.0, 6.0, 6.0, horizontalSumv(v_f64_3(1.0, 2.0, 3.0)));
    }

    TEST_METHOD(horizontalSumIgnoresTheFourthLane) {
      Assert::AreEqual(6.0, horizontalSum(withNaNInFourthLane(1.0, 2.0, 3.0)));
      Assert::AreEqual(6.0, horizontalSum(withInfinityInFourthLane(1.0, 2.0, 3.0)));
      assertComponents(6.0, 6.0, 6.0, horizontalSumv(withNaNInFourthLane(1.0, 2.0, 3.0)));
    }

    TEST_METHOD(computesDot) {
      const v_f64_3 a{1.0, 2.0, 3.0};
      const v_f64_3 b{4.0, -5.0, 6.0};
      Assert::AreEqual(12.0, dot(a, b));
      assertComponents(12.0, 12.0, 12.0, dotv(a, b));
    }

    TEST_METHOD(dotIgnoresTheFourthLane) {
      const auto a = withNaNInFourthLane(1.0, 2.0, 3.0);
      const auto b = withInfinityInFourthLane(4.0, -5.0, 6.0);
      Assert::AreEqual(12.0, dot(a, b));
      Assert::AreEqual(12.0, dot(b, a));
      assertComponents(12.0, 12.0, 12.0, dotv(a, b));
    }

    TEST_METHOD(computesLengthAndReciprocalLength) {
      const v_f64_3 v{2.0, 3.0, 6.0};
      Assert::AreEqual(7.0, length(v));
      assertComponents(7.0, 7.0, 7.0, lengthv(v));
      Assert::AreEqual(1.0 / 7.0, rlength(v), 1e-3);
      assertComponents(1.0 / 7.0, 1.0 / 7.0, 1.0 / 7.0, rlengthv(v), 1e-3);
    }

    TEST_METHOD(lengthIgnoresTheFourthLane) {
      Assert::AreEqual(7.0, length(withNaNInFourthLane(2.0, 3.0, 6.0)));
      Assert::AreEqual(7.0, length(withInfinityInFourthLane(2.0, 3.0, 6.0)));
      Assert::AreEqual(1.0 / 7.0, rlength(withNaNInFourthLane(2.0, 3.0, 6.0)), 1e-3);
      assertComponents(7.0, 7.0, 7.0, lengthv(withNaNInFourthLane(2.0, 3.0, 6.0)));
    }

    TEST_METHOD(normalizes) {
      const auto actual = normalize(v_f64_3(2.0, 3.0, 6.0));
      assertComponents(2.0 / 7.0, 3.0 / 7.0, 6.0 / 7.0, actual, Tolerance);
      Assert::AreEqual(1.0, length(actual), Tolerance);
    }

    TEST_METHOD(normalizeIgnoresTheFourthLane) {
      const auto expected = normalize(v_f64_3(2.0, 3.0, 6.0));
      assertComponents(x(expected), y(expected), z(expected), normalize(withNaNInFourthLane(2.0, 3.0, 6.0)));
      assertComponents(x(expected), y(expected), z(expected), normalize(withInfinityInFourthLane(2.0, 3.0, 6.0)));
    }

    TEST_METHOD(computesDistance) {
      const v_f64_3 a{1.0, 2.0, 3.0};
      const v_f64_3 b{3.0, 5.0, 9.0};
      Assert::AreEqual(7.0, distance(a, b));
      Assert::AreEqual(7.0, distance(b, a));
      assertComponents(7.0, 7.0, 7.0, distancev(a, b));
      Assert::AreEqual(7.0, distance(withNaNInFourthLane(1.0, 2.0, 3.0), withInfinityInFourthLane(3.0, 5.0, 9.0)));
    }

    TEST_METHOD(reflects) {
      const v_f64_3 incident{1.0, -1.0, 0.0};
      const v_f64_3 normal{0.0, 1.0, 0.0};
      assertComponents(1.0, 1.0, 0.0, reflect(incident, normal));
      assertComponents(1.0, 1.0, 0.0, reflect(incident, normal, dotv(normal, incident)));
      assertComponents(
          1.0, 1.0, 0.0, reflect(withNaNInFourthLane(1.0, -1.0, 0.0), withInfinityInFourthLane(0.0, 1.0, 0.0))
      );
    }

    TEST_METHOD(refractEtaOfOneKeepsTheDirection) {
      const auto incident = normalize(v_f64_3(1.0, -1.0, 0.5));
      const v_f64_3 normal{0.0, 1.0, 0.0};
      const auto actual = refractEta(incident, normal, One<v_f64_3>());
      assertComponents(x(incident), y(incident), z(incident), actual, Tolerance);
    }

    TEST_METHOD(refractEtaBendsTowardsTheNormal) {
      const auto incident = normalize(v_f64_3(1.0, -1.0, 0.0));
      const v_f64_3 normal{0.0, 1.0, 0.0};
      const Float_64 eta = 1.0 / 1.5;
      const auto actual = refractEta(incident, normal, v_f64_3(eta));
      // Snell: sin(t) = eta * sin(i)
      const Float_64 sinT = eta * x(incident);
      assertComponents(sinT, -std::sqrt(1.0 - sinT * sinT), 0.0, actual, Tolerance);
      Assert::AreEqual(1.0, length(actual), Tolerance);
    }

    TEST_METHOD(refractEtaReturnsZeroOnTotalInternalReflection) {
      const auto incident = normalize(v_f64_3(1.0, -0.1, 0.0));
      const v_f64_3 normal{0.0, 1.0, 0.0};
      assertComponents(0.0, 0.0, 0.0, refractEta(incident, normal, v_f64_3(1.5)));
    }

    TEST_METHOD(refractEtaIgnoresTheFourthLane) {
      const Float_64 eta = 1.0 / 1.5;
      const auto expected = refractEta(normalize(v_f64_3(1.0, -1.0, 0.0)), v_f64_3(0.0, 1.0, 0.0), v_f64_3(eta));
      // a negative fourth lane of 1 - sin^2 must not count as total internal reflection
      const auto actual = refractEta(
          normalize(withNaNInFourthLane(1.0, -1.0, 0.0)), withInfinityInFourthLane(0.0, 1.0, 0.0),
          withInfinityInFourthLane(eta, eta, eta)
      );
      assertComponents(x(expected), y(expected), z(expected), actual);
    }

    TEST_METHOD(refractTakesTheRatioForEnteringFromXAndForLeavingFromY) {
      const v_f64_3 normal{0.0, 1.0, 0.0};
      const Float_64 enter = 1.0 / 1.5;
      const Float_64 leave = 1.5;
      const v_f64_3 eta{enter, leave};

      const auto entering = normalize(v_f64_3(1.0, -1.0, 0.0));
      const auto expectedEntering = refractEta(entering, normal, v_f64_3(enter));
      assertComponents(
          x(expectedEntering), y(expectedEntering), z(expectedEntering), refract(entering, normal, eta), Tolerance
      );

      const auto leaving = normalize(v_f64_3(0.2, 1.0, 0.0));
      const auto expectedLeaving = refractEta(leaving, -normal, v_f64_3(leave));
      assertComponents(
          x(expectedLeaving), y(expectedLeaving), z(expectedLeaving), refract(leaving, normal, eta), Tolerance
      );
    }

    TEST_METHOD(refractFollowsTheCullingOrientation) {
      const v_f64_3 normal{0.0, 1.0, 0.0};
      const Float_64 enter = 1.0 / 1.5;
      const Float_64 leave = 1.5;
      const v_f64_3 eta{enter, leave};
      const auto entering = normalize(v_f64_3(1.0, -1.0, 0.0));
      const auto leaving = normalize(v_f64_3(0.2, 1.0, 0.0));
      const auto expectedEntering = refractEta(entering, normal, v_f64_3(enter));
      const auto expectedLeaving = refractEta(leaving, -normal, v_f64_3(leave));

      const v_f64_3::VectorBoolType front{-1, 0, 0};
      const v_f64_3::VectorBoolType back{0, -1, 0};
      const v_f64_3::VectorBoolType none{0, 0, 0};
      assertComponents(
          x(expectedEntering), y(expectedEntering), z(expectedEntering), refract(front, entering, normal, eta),
          Tolerance
      );
      assertComponents(
          x(expectedLeaving), y(expectedLeaving), z(expectedLeaving), refract(back, leaving, normal, eta), Tolerance
      );
      assertComponents(
          x(expectedEntering), y(expectedEntering), z(expectedEntering), refract(none, entering, normal, eta), Tolerance
      );
      assertComponents(
          x(expectedLeaving), y(expectedLeaving), z(expectedLeaving),
          refract(none, leaving, normal, dotv(normal, leaving), eta), Tolerance
      );
    }

    TEST_METHOD(mixes) {
      const v_f64_3 a{0.0, 10.0, -4.0};
      const v_f64_3 b{4.0, 20.0, 4.0};
      assertComponents(1.0, 12.5, -2.0, mix(a, b, 0.25), Tolerance);
      assertComponents(0.0, 15.0, 4.0, mix(a, b, v_f64_3(0.0, 0.5, 1.0)), Tolerance);
    }

    TEST_METHOD(computesTheMultiplyAddFamily) {
      const v_f64_3 a{1.0, 2.0, 3.0};
      const v_f64_3 b{4.0, 3.0, 2.0};
      const v_f64_3 c{10.0, 20.0, 30.0};
      assertComponents(14.0, 26.0, 36.0, multiplyAdd(a, b, c));
      assertComponents(-6.0, -14.0, -24.0, multiplySub(a, b, c));
      assertComponents(6.0, 14.0, 24.0, negativeMultiplyAdd(a, b, c));
      assertComponents(-14.0, -26.0, -36.0, negativeMultiplySub(a, b, c));
      // alternating: subtracts in x and z, adds in y; multiplySubAdd is the reverse
      assertComponents(-6.0, 26.0, -24.0, multiplyAddSub(a, b, c));
      assertComponents(14.0, -14.0, 36.0, multiplySubAdd(a, b, c));
    }

    TEST_METHOD(addSubtractAlternates) {
      const v_f64_3 a{10.0, 20.0, 30.0};
      const v_f64_3 b{1.0, 2.0, 3.0};
      assertComponents(9.0, 22.0, 27.0, addSubtract(a, b));
    }

    TEST_METHOD(isNegativeReturnsOneBitPerComponent) {
      Assert::AreEqual(Int_64{0}, isNegative(v_f64_3(1.0, 2.0, 3.0)));
      Assert::AreEqual(static_cast<Int_64>(VectorBits::X), isNegative(v_f64_3(-1.0, 2.0, 3.0)));
      Assert::AreEqual(static_cast<Int_64>(VectorBits::Y | VectorBits::Z), isNegative(v_f64_3(1.0, -2.0, -3.0)));
      Assert::AreEqual(
          static_cast<Int_64>(VectorBits::X | VectorBits::Y | VectorBits::Z), isNegative(v_f64_3(-1.0, -2.0, -3.0))
      );
    }

    TEST_METHOD(isNegativeIgnoresTheFourthLane) {
      Assert::AreEqual(Int_64{0}, isNegative(withNegativeInfinityInFourthLane(1.0, 2.0, 3.0)));
      Assert::AreEqual(Int_64{0}, isNegative(v_f64_3(v_f64_4(1.0, 2.0, 3.0, -1.0).components)));
      const v_f64_3 negativeZ{v_f64_4(1.0, 2.0, -3.0, -NotANumber<Float_64>()).components};
      Assert::AreEqual(static_cast<Int_64>(VectorBits::Z), isNegative(negativeZ));
    }

    TEST_METHOD(isNaNMarksTheNaNComponents) {
      const v_f64_3 given{1.0, NotANumber<Float_64>(), 3.0};
      const auto mask = isNaN(given);
      Assert::AreEqual(Int_64{0}, x(mask));
      Assert::AreEqual(Int_64{-1}, y(mask));
      Assert::AreEqual(Int_64{0}, z(mask));
      Assert::IsTrue(anyTrue(mask));
      Assert::IsFalse(anyTrue(isNaN(withNaNInFourthLane(1.0, 2.0, 3.0))), L"fourth lane counted", LINE_INFO());

      const auto either = isNaN(given, v_f64_3(NotANumber<Float_64>(), 2.0, 3.0));
      Assert::AreEqual(Int_64{-1}, x(either));
      Assert::AreEqual(Int_64{-1}, y(either));
      Assert::AreEqual(Int_64{0}, z(either));
    }

    TEST_METHOD(computesSquareAndRoots) {
      const v_f64_3 v{4.0, 9.0, 16.0};
      assertComponents(16.0, 81.0, 256.0, sqr(v));
      assertComponents(2.0, 3.0, 4.0, sqrt(v));
      assertComponents(0.25, 1.0 / 9.0, 0.0625, reciprocal(v), 1e-3);
      assertComponents(0.5, 1.0 / 3.0, 0.25, rsqrt(v), 1e-3);
    }

    TEST_METHOD(rounds) {
      const v_f64_3 v{1.25, -1.25, 2.75};
      assertComponents(2.0, -1.0, 3.0, ceil(v));
      assertComponents(1.0, -2.0, 2.0, floor(v));
      assertComponents(1.0, -1.0, 3.0, round(v));
      assertComponents(0.25, 0.75, 0.75, fract(v));
    }

    TEST_METHOD(moduloFloors) {
      const v_f64_3 a{5.5, -1.0, 7.0};
      const v_f64_3 b{2.0, 3.0, -4.0};
      // the result has the sign of b
      assertComponents(1.5, 2.0, -1.0, modulo(a, b), Tolerance);
    }

    TEST_METHOD(computesAbs) {
      const auto v = opaque(v_f64_3(-1.0, 2.0, -0.0));
      assertComponents(1.0, 2.0, 0.0, abs(v));
      Assert::AreEqual(Int_64{0}, isNegative(abs(v)));
    }

    TEST_METHOD(clamps) {
      const v_f64_3 v{-5.0, 0.5, 5.0};
      assertComponents(-1.0, 0.5, 2.0, clamp(v, v_f64_3(-1.0), v_f64_3(2.0)));
    }

    TEST_METHOD(computesCross) {
      assertComponents(0.0, 0.0, 1.0, cross(OneX<v_f64_3>(), OneY<v_f64_3>()));
      assertComponents(1.0, 0.0, 0.0, cross(OneY<v_f64_3>(), OneZ<v_f64_3>()));
      assertComponents(0.0, 1.0, 0.0, cross(OneZ<v_f64_3>(), OneX<v_f64_3>()));
      assertComponents(0.0, 0.0, -1.0, cross(OneY<v_f64_3>(), OneX<v_f64_3>()));

      const v_f64_3 a{1.0, 2.0, 3.0};
      const v_f64_3 b{4.0, 5.0, 6.0};
      assertComponents(-3.0, 6.0, -3.0, cross(a, b));
      assertComponents(
          -3.0, 6.0, -3.0, cross(withNaNInFourthLane(1.0, 2.0, 3.0), withInfinityInFourthLane(4.0, 5.0, 6.0))
      );
    }

    TEST_METHOD(computesArgminAndArgmax) {
      Assert::AreEqual(VectorIndices::X, argmin(v_f64_3(1.0, 2.0, 3.0)));
      Assert::AreEqual(VectorIndices::Y, argmin(v_f64_3(2.0, 1.0, 3.0)));
      Assert::AreEqual(VectorIndices::Z, argmin(v_f64_3(2.0, 3.0, 1.0)));
      Assert::AreEqual(VectorIndices::X, argmax(v_f64_3(3.0, 2.0, 1.0)));
      Assert::AreEqual(VectorIndices::Y, argmax(v_f64_3(2.0, 3.0, 1.0)));
      Assert::AreEqual(VectorIndices::Z, argmax(v_f64_3(1.0, 2.0, 3.0)));
    }

    TEST_METHOD(argminAndArgmaxReturnTheHighestIndexAmongEqualExtrema) {
      Assert::AreEqual(VectorIndices::Z, argmin(v_f64_3(1.0, 1.0, 1.0)));
      Assert::AreEqual(VectorIndices::Y, argmin(v_f64_3(1.0, 1.0, 2.0)));
      Assert::AreEqual(VectorIndices::Z, argmin(v_f64_3(1.0, 2.0, 1.0)));
      Assert::AreEqual(VectorIndices::Z, argmax(v_f64_3(1.0, 1.0, 1.0)));
      Assert::AreEqual(VectorIndices::Y, argmax(v_f64_3(2.0, 2.0, 1.0)));
      Assert::AreEqual(VectorIndices::Z, argmax(v_f64_3(2.0, 1.0, 2.0)));
    }

    TEST_METHOD(argminAndArgmaxIgnoreTheFourthLane) {
      Assert::AreEqual(VectorIndices::Y, argmin(withNaNInFourthLane(2.0, 1.0, 3.0)));
      Assert::AreEqual(VectorIndices::Y, argmin(withNegativeInfinityInFourthLane(2.0, 1.0, 3.0)));
      Assert::AreEqual(VectorIndices::X, argmin(withNegativeInfinityInFourthLane(1.0, 2.0, 3.0)));
      Assert::AreEqual(VectorIndices::Y, argmax(withNaNInFourthLane(2.0, 3.0, 1.0)));
      Assert::AreEqual(VectorIndices::Y, argmax(withInfinityInFourthLane(2.0, 3.0, 1.0)));
      Assert::AreEqual(VectorIndices::X, argmax(withInfinityInFourthLane(3.0, 2.0, 1.0)));
    }

    TEST_METHOD(evaluatesTruthBySignBits) {
      const v_f64_3 none{1.0, 2.0, 3.0};
      const v_f64_3 some{1.0, -2.0, 3.0};
      const v_f64_3 all{-1.0, -2.0, -3.0};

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
      const auto allWithPositive = withInfinityInFourthLane(-1.0, -2.0, -3.0);
      Assert::IsTrue(allTrue(allWithPositive));
      Assert::IsFalse(anyFalse(allWithPositive));

      // fourth lane negative (sign bit set): must not make "any" true
      const auto noneWithNegative = withNegativeInfinityInFourthLane(1.0, 2.0, 3.0);
      Assert::IsFalse(anyTrue(noneWithNegative));
      Assert::IsTrue(allFalse(noneWithNegative));

      const v_f64_3 noneWithNegativeNaN{v_f64_4(1.0, 2.0, 3.0, -NotANumber<Float_64>()).components};
      Assert::IsFalse(anyTrue(noneWithNegativeNaN));
      Assert::IsTrue(allFalse(noneWithNegativeNaN));
      Assert::IsTrue(anyFalse(noneWithNegativeNaN));
      Assert::IsFalse(allTrue(noneWithNegativeNaN));
    }

    TEST_METHOD(comparisonsEvaluateOverThreeLanesDespiteNaNInTheFourth) {
      const auto a = withNaNInFourthLane(1.0, 2.0, 3.0);
      const auto b = withNaNInFourthLane(1.0, 2.0, 3.0);
      const auto c = withNaNInFourthLane(1.0, 2.0, 4.0);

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
