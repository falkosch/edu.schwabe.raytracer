#include "vectorization_tests.h"

namespace vectorization::test {
  TEST_CLASS(v_f32_4_FunctionsTrigonometryTest) {
  public:
    TEST_METHOD(computesLog) {
      const auto test = StandardSample::transcendentalFloatConstants<v_f32_4::ValueType>();

      auto matchers = {Compare::nearEqualsRelative<v_f32_4>, // Half
                       Compare::isBothNotANumber<v_f32_4>,
                       Compare::equalsOrdered<v_f32_4>, // One
                       Compare::isBothNotANumber<v_f32_4>,
                       Compare::nearEqualsRelative<v_f32_4>, // OneHalf
                       Compare::isBothNotANumber<v_f32_4>,

                       Compare::nearEqualsRelative<v_f32_4>, // Two
                       Compare::isBothNotANumber<v_f32_4>,
                       Compare::nearEqualsRelative<v_f32_4>, // Pi
                       Compare::isBothNotANumber<v_f32_4>,
                       Compare::nearEqualsRelative<v_f32_4>, // ReciprocalPi
                       Compare::isBothNotANumber<v_f32_4>,
                       Compare::nearEqualsRelative<v_f32_4>, // DegreeToRadian
                       Compare::isBothNotANumber<v_f32_4>,

                       Compare::nearEqualsRelative<v_f32_4>, // RadianToDegree
                       Compare::isBothNotANumber<v_f32_4>,
                       Compare::nearEqualsRelative<v_f32_4>, // RadianToUniform
                       Compare::isBothNotANumber<v_f32_4>,
                       Compare::nearEqualsRelative<v_f32_4>, // Sin45
                       Compare::isBothNotANumber<v_f32_4>,

                       Compare::nearEqualsRelative<v_f32_4>, // Epsilon
                       Compare::isBothNotANumber<v_f32_4>,
                       Compare::nearEqualsRelative<v_f32_4>, // SelfOcclusionEpsilon
                       Compare::isBothNotANumber<v_f32_4>,
                       Compare::nearEqualsRelative<v_f32_4>, // min
                       Compare::isBothNotANumber<v_f32_4>,
                       Compare::nearEqualsRelative<v_f32_4>, // epsilon
                       Compare::isBothNotANumber<v_f32_4>};

      auto matcher = matchers.begin();
      for (auto i = Zero<ASizeT>(); i < test.size(); ++i, ++matcher) {
        const auto testValue = test.at(i);
        auto testVector = v_f32_4(testValue);
        auto actual = vectorization::log(testVector);
        auto expected = v_f32_4(std::log(testValue));
        auto match = (*matcher)(actual, expected);

        auto message = MessageFormat::forFunction(i, testValue, "value mismatch ", x(actual), " !~~ ", x(expected));
        Assert::IsTrue(allTrue(match), message.c_str(), LINE_INFO());
      }
    }

    TEST_METHOD(computesLogEdgeCases) {
      const auto limits = vectorization::log(
          opaque(v_f32_4(0.0f, -0.0f, Infinity<Float_32>(), std::numeric_limits<Float_32>::max()))
      );
      Assert::AreEqual(NegativeInfinity<Float_32>(), x(limits), L"log(0)", LINE_INFO());
      Assert::AreEqual(NegativeInfinity<Float_32>(), y(limits), L"log(-0)", LINE_INFO());
      Assert::AreEqual(Infinity<Float_32>(), z(limits), L"log(inf)", LINE_INFO());
      Assert::AreEqual(88.722839f, w(limits), 1e-4f, L"log(max)", LINE_INFO());

      const auto invalid = vectorization::log(
          opaque(v_f32_4(NotANumber<Float_32>(), -NotANumber<Float_32>(), -1.0f, NegativeInfinity<Float_32>()))
      );
      Assert::AreEqual(0b1111, isNegative(isNaN(invalid)), L"log(NaN), log(-NaN), log(-1), log(-inf)", LINE_INFO());
    }

    TEST_METHOD(computesExp) {
      const auto test = StandardSample::transcendentalFloatConstants<v_f32_4::ValueType>();

      auto matchers = {Compare::nearEqualsRelativeApproximation<v_f32_4>, // Half
                       Compare::nearEqualsRelativeApproximation<v_f32_4>,
                       Compare::nearEqualsRelativeApproximation<v_f32_4>, // One
                       Compare::nearEqualsRelativeApproximation<v_f32_4>,
                       Compare::nearEqualsRelativeApproximation<v_f32_4>, // OneHalf
                       Compare::nearEqualsRelativeApproximation<v_f32_4>,

                       Compare::nearEqualsRelativeApproximation<v_f32_4>, // Two
                       Compare::nearEqualsRelativeApproximation<v_f32_4>,
                       Compare::nearEqualsRelativeApproximation<v_f32_4>, // Pi
                       Compare::nearEqualsRelativeApproximation<v_f32_4>,
                       Compare::nearEqualsRelativeApproximation<v_f32_4>, // ReciprocalPi
                       Compare::nearEqualsRelativeApproximation<v_f32_4>,
                       Compare::nearEqualsRelativeApproximation<v_f32_4>, // DegreeToRadian
                       Compare::nearEqualsRelativeApproximation<v_f32_4>,

                       Compare::nearEqualsRelativeApproximation<v_f32_4>, // RadianToDegree
                       Compare::nearEqualsRelativeApproximation<v_f32_4>,
                       Compare::nearEqualsRelativeApproximation<v_f32_4>, // RadianToUniform
                       Compare::nearEqualsRelativeApproximation<v_f32_4>,
                       Compare::nearEqualsRelativeApproximation<v_f32_4>, // Sin45
                       Compare::nearEqualsRelativeApproximation<v_f32_4>,

                       Compare::nearEqualsRelativeApproximation<v_f32_4>, // Epsilon
                       Compare::nearEqualsRelativeApproximation<v_f32_4>,
                       Compare::nearEqualsRelativeApproximation<v_f32_4>, // SelfOcclusionEpsilon
                       Compare::nearEqualsRelativeApproximation<v_f32_4>,
                       Compare::nearEqualsRelativeApproximation<v_f32_4>, // min
                       Compare::nearEqualsRelativeApproximation<v_f32_4>,
                       Compare::nearEqualsRelativeApproximation<v_f32_4>, // epsilon
                       Compare::nearEqualsRelativeApproximation<v_f32_4>};

      auto matcher = matchers.begin();
      for (auto i = Zero<ASizeT>(); i < test.size(); ++i, ++matcher) {
        const auto testValue = test.at(i);
        auto actual = vectorization::exp(v_f32_4(testValue));
        auto expected = v_f32_4(std::exp(testValue));
        auto match = (*matcher)(actual, expected);

        auto message = MessageFormat::forFunction(i, testValue, "value mismatch ", x(actual), " !~~ ", x(expected));
        Assert::IsTrue(allTrue(match), message.c_str(), LINE_INFO());
      }
    }

    TEST_METHOD(computesExpEdgeCases) {
      const auto upper = vectorization::exp(opaque(v_f32_4(Infinity<Float_32>(), 100.0f, 88.0f, 88.72f)));
      Assert::AreEqual(Infinity<Float_32>(), x(upper), L"exp(inf)", LINE_INFO());
      Assert::AreEqual(Infinity<Float_32>(), y(upper), L"exp(100)", LINE_INFO());
      Assert::AreEqual(1.0f, z(upper) / std::exp(88.0f), 1e-5f, L"exp(88)", LINE_INFO());
      Assert::AreEqual(Infinity<Float_32>(), w(upper), L"exp(88.72), 2^n beyond the range", LINE_INFO());

      const auto invalid =
          vectorization::exp(opaque(v_f32_4(NotANumber<Float_32>(), 0.0f, -NotANumber<Float_32>(), 0.0f)));
      Assert::AreEqual(0b0101, isNegative(isNaN(invalid)), L"exp(NaN), exp(-NaN)", LINE_INFO());

      auto expNegInf = vectorization::exp(v_f32_4(NegativeInfinity<v_f32_4::ValueType>()));
      Assert::IsTrue(
          allTrue(expNegInf == v_f32_4(Zero<v_f32_4::ValueType>())), L"exp(-inf) should be 0", LINE_INFO()
      );
    }

    TEST_METHOD(computesPow) {
      const v_f32_4 base{2.0f, 3.0f, 4.0f, 10.0f};
      const v_f32_4 exponent{3.0f, 2.0f, 0.5f, 1.0f};
      const auto result = pow(base, exponent);
      // 2^3=8, 3^2=9, 4^0.5=2, 10^1=10
      Assert::AreEqual(8.0f, x(result), 0.01f, L"X mismatch", LINE_INFO());
      Assert::AreEqual(9.0f, y(result), 0.01f, L"Y mismatch", LINE_INFO());
      Assert::AreEqual(2.0f, z(result), 0.01f, L"Z mismatch", LINE_INFO());
      Assert::AreEqual(10.0f, w(result), 0.01f, L"W mismatch", LINE_INFO());
    }

    TEST_METHOD(computesPowWithScalarExponent) {
      const v_f32_4 base{1.0f, 2.0f, 3.0f, 4.0f};
      const auto result = pow(base, 2.0f);
      // 1^2=1, 2^2=4, 3^2=9, 4^2=16
      Assert::AreEqual(1.0f, x(result), 0.01f, L"X mismatch", LINE_INFO());
      Assert::AreEqual(4.0f, y(result), 0.01f, L"Y mismatch", LINE_INFO());
      Assert::AreEqual(9.0f, z(result), 0.01f, L"Z mismatch", LINE_INFO());
      Assert::AreEqual(16.0f, w(result), 0.01f, L"W mismatch", LINE_INFO());
    }

    TEST_METHOD(cbrtMatchesStdCbrtOverTheBinades) {
      // from 1e-24 by 1.73 % each up to 1e27
      auto value = 1e-24f;
      for (auto step = 0; step < 6847; ++step, value *= 1.0173f) {
        const auto actual = cbrt(v_f32_4(value, -value, 8.0f * value, value));
        const auto expected = std::cbrt(value);
        const auto tolerance = 3e-7f * expected;
        auto message = MessageFormat::forFunction(0, value, "cbrt mismatch ", x(actual), " !~~ ", expected);
        Assert::AreEqual(expected, x(actual), tolerance, message.c_str(), LINE_INFO());
        Assert::AreEqual(-x(actual), y(actual), L"odd", LINE_INFO());
        Assert::AreEqual(2.0f * expected, z(actual), 2.0f * tolerance, L"of the eightfold value", LINE_INFO());
        Assert::AreEqual(x(actual), w(actual), L"every lane alike", LINE_INFO());
      }
    }

    TEST_METHOD(cbrtOfZeroIsZero) {
      const auto result = cbrt(v_f32_4(0.0f, 27.0f, -0.0f, -1.0f));
      Assert::AreEqual(0.0f, x(result), L"0", LINE_INFO());
      Assert::AreEqual(3.0f, y(result), 1e-6f, L"27", LINE_INFO());
      Assert::AreEqual(0.0f, z(result), L"-0", LINE_INFO());
      Assert::AreEqual(-1.0f, w(result), 1e-6f, L"-1", LINE_INFO());
    }

    TEST_METHOD(computesLog3) {
      const v_f32_4 given{std::exp(1.0f), std::exp(2.0f), std::exp(3.0f), 999.0f};
      const auto result = log3(given);
      // log3 computes log for X,Y,Z and preserves W from input
      Assert::AreEqual(1.0f, x(result), 0.001f, L"X mismatch", LINE_INFO());
      Assert::AreEqual(2.0f, y(result), 0.001f, L"Y mismatch", LINE_INFO());
      Assert::AreEqual(3.0f, z(result), 0.001f, L"Z mismatch", LINE_INFO());
      Assert::AreEqual(999.0f, w(result), L"W should be preserved from input", LINE_INFO());
    }

    TEST_METHOD(computesExp3) {
      const v_f32_4 given{0.0f, 1.0f, 2.0f, 999.0f};
      const auto result = exp3(given);
      // exp3 computes exp for X,Y,Z and preserves W from input
      Assert::AreEqual(1.0f, x(result), 0.001f, L"X mismatch", LINE_INFO());
      Assert::AreEqual(std::exp(1.0f), y(result), 0.01f, L"Y mismatch", LINE_INFO());
      Assert::AreEqual(std::exp(2.0f), z(result), 0.01f, L"Z mismatch", LINE_INFO());
      Assert::AreEqual(999.0f, w(result), L"W should be preserved from input", LINE_INFO());
    }

    TEST_METHOD(powMatchesStdPowOverBasesAndExponents) {
      // exp(exponent * log(base)): the relative error grows with |exponent * log(base)|
      for (const auto exponent : {-2.5f, -1.0f, -0.25f, 0.0f, 1.0f / 2.4f, 1.0f / 2.2f, 0.5f, 1.0f, 2.4f, 5.0f}) {
        // from 1e-4 by 37 % each up to 1e4
        auto base = 1e-4f;
        for (auto step = 0; step < 59; ++step, base *= 1.37f) {
          const auto actual = pow(v_f32_4(base), v_f32_4(exponent));
          const auto expected = std::pow(base, exponent);
          const auto tolerance = 1e-5f * expected;
          auto message = MessageFormat::forFunction(0, base, "pow mismatch ", x(actual), " !~~ ", expected);
          Assert::AreEqual(expected, x(actual), tolerance, message.c_str(), LINE_INFO());
          Assert::AreEqual(x(actual), w(actual), L"every lane alike", LINE_INFO());
          Assert::AreEqual(
              x(actual), x(pow(v_f32_4(base), exponent)), L"scalar exponent as its broadcast", LINE_INFO()
          );
        }
      }
    }

    TEST_METHOD(powOfZeroFollowsTheExponentsSign) {
      const auto result = pow(Zero<v_f32_4>(), v_f32_4(2.0f, 0.0f, -1.0f, 0.5f));
      Assert::AreEqual(0.0f, x(result), L"0^2", LINE_INFO());
      Assert::AreEqual(1.0f, y(result), L"0^0", LINE_INFO());
      Assert::AreEqual(Infinity<Float_32>(), z(result), L"0^-1", LINE_INFO());
      Assert::AreEqual(0.0f, w(result), L"0^0.5", LINE_INFO());
    }

    TEST_METHOD(powOfInfinityFollowsTheExponentsSign) {
      const auto result = pow(opaque(v_f32_4(Infinity<Float_32>())), v_f32_4(2.0f, 0.0f, -1.0f, 0.5f));
      Assert::AreEqual(Infinity<Float_32>(), x(result), L"inf^2", LINE_INFO());
      Assert::AreEqual(1.0f, y(result), L"inf^0", LINE_INFO());
      Assert::AreEqual(0.0f, z(result), L"inf^-1", LINE_INFO());
      Assert::AreEqual(Infinity<Float_32>(), w(result), L"inf^0.5", LINE_INFO());
    }

    TEST_METHOD(powPassesNotANumberOn) {
      const auto nan = NotANumber<Float_32>();
      const auto result = pow(opaque(v_f32_4(nan, 2.0f, 2.0f, -2.0f)), opaque(v_f32_4(2.0f, nan, 3.0f, 0.0f)));
      Assert::AreEqual(0b1011, isNegative(isNaN(result)), L"NaN^2, 2^NaN, (-2)^0", LINE_INFO());
      Assert::AreEqual(8.0f, z(result), 1e-5f, L"2^3 next to them", LINE_INFO());
    }

    TEST_METHOD(powOfANegativeBaseIsNotANumber) {
      // unlike std::pow, also for integer exponents
      const auto result = pow(v_f32_4(-2.0f, -0.5f, 2.0f, -1.0f), v_f32_4(2.0f, 0.5f, 2.0f, 3.0f));
      Assert::IsTrue(vectorization::isNaN(x(result)), L"(-2)^2", LINE_INFO());
      Assert::IsTrue(vectorization::isNaN(y(result)), L"(-0.5)^0.5", LINE_INFO());
      Assert::AreEqual(4.0f, z(result), 1e-5f, L"2^2 next to them", LINE_INFO());
      Assert::IsTrue(vectorization::isNaN(w(result)), L"(-1)^3", LINE_INFO());
    }

    TEST_METHOD(atan2MatchesStdAtan2AroundTheCircle) {
      // every 1.5 degrees at several radii, the axes and the diagonals among them
      for (const auto radius : {1e-3f, 1.0f, 250.0f}) {
        for (auto step = -120; step <= 120; ++step) {
          const auto angle = static_cast<Float_32>(step) * (Pi<Float_32>() / 120.0f);
          const auto px = radius * std::cos(angle);
          const auto py = radius * std::sin(angle);
          const auto actual = atan2(v_f32_4(px), v_f32_4(py));
          auto message = MessageFormat::forFunction(0, angle, "atan2 mismatch ", x(actual), " !~~ ", std::atan2(py, px));
          Assert::AreEqual(std::atan2(py, px), x(actual), 1e-6f, message.c_str(), LINE_INFO());
          Assert::AreEqual(x(actual), w(actual), L"every lane alike", LINE_INFO());
        }
      }
    }

    TEST_METHOD(atan2OfTheAxesAndTheOrigin) {
      Assert::AreEqual(0.0f, x(atan2(v_f32_4(2.0f), v_f32_4(0.0f))), L"+x", LINE_INFO());
      Assert::AreEqual(Pi<Float_32>() * 0.5f, x(atan2(v_f32_4(0.0f), v_f32_4(3.0f))), 1e-7f, L"+y", LINE_INFO());
      Assert::AreEqual(Pi<Float_32>(), x(atan2(v_f32_4(-2.0f), v_f32_4(0.0f))), 1e-7f, L"-x", LINE_INFO());
      Assert::AreEqual(-Pi<Float_32>() * 0.5f, x(atan2(v_f32_4(0.0f), v_f32_4(-3.0f))), 1e-7f, L"-y", LINE_INFO());
      Assert::AreEqual(0.0f, x(atan2(v_f32_4(0.0f), v_f32_4(0.0f))), L"the origin", LINE_INFO());
    }

    TEST_METHOD(computesPow3) {
      const v_f32_4 base{2.0f, 3.0f, 4.0f, 999.0f};
      const v_f32_4 exponent{3.0f, 2.0f, 0.5f, 999.0f};
      const auto result = pow3(base, exponent);
      // pow3 computes pow for X,Y,Z and preserves W from base
      Assert::AreEqual(8.0f, x(result), 0.01f, L"X mismatch", LINE_INFO());
      Assert::AreEqual(9.0f, y(result), 0.01f, L"Y mismatch", LINE_INFO());
      Assert::AreEqual(2.0f, z(result), 0.01f, L"Z mismatch", LINE_INFO());
      Assert::AreEqual(999.0f, w(result), L"W should be preserved from base", LINE_INFO());
    }

    TEST_METHOD(computesPow3WithScalarExponent) {
      const v_f32_4 base{1.0f, 2.0f, 3.0f, 999.0f};
      const auto result = pow3(base, 2.0f);
      // pow3 computes pow for X,Y,Z and preserves W from base
      Assert::AreEqual(1.0f, x(result), 0.01f, L"X mismatch", LINE_INFO());
      Assert::AreEqual(4.0f, y(result), 0.01f, L"Y mismatch", LINE_INFO());
      Assert::AreEqual(9.0f, z(result), 0.01f, L"Z mismatch", LINE_INFO());
      Assert::AreEqual(999.0f, w(result), L"W should be preserved from base", LINE_INFO());
    }

    TEST_METHOD(computesSinAgainstStdSinOverTranscendentalConstants) {
      // Use per-component absolute tolerance rather than nearEqualsRelative because
      // sin crosses zero at multiples of pi, where relative comparison is ill-defined.
      const auto test = StandardSample::transcendentalFloatConstants<v_f32_4::ValueType>();
      constexpr auto tolerance = 1e-5f;

      for (auto i = Zero<ASizeT>(); i < test.size(); ++i) {
        const auto testValue = test.at(i);
        const auto actual = vectorization::sin(v_f32_4(testValue));
        const auto expected = std::sin(testValue);

        auto message = MessageFormat::forFunction(i, testValue, "sin mismatch ", x(actual), " !~~ ", expected);
        Assert::AreEqual(expected, x(actual), tolerance, message.c_str(), LINE_INFO());
      }
    }

    TEST_METHOD(computesCosAgainstStdCosOverTranscendentalConstants) {
      const auto test = StandardSample::transcendentalFloatConstants<v_f32_4::ValueType>();
      constexpr auto tolerance = 1e-5f;

      for (auto i = Zero<ASizeT>(); i < test.size(); ++i) {
        const auto testValue = test.at(i);
        const auto actual = vectorization::cos(v_f32_4(testValue));
        const auto expected = std::cos(testValue);

        auto message = MessageFormat::forFunction(i, testValue, "cos mismatch ", x(actual), " !~~ ", expected);
        Assert::AreEqual(expected, x(actual), tolerance, message.c_str(), LINE_INFO());
      }
    }

    TEST_METHOD(computesSinAtCriticalAngles) {
      constexpr auto tolerance = 1e-5f;
      const v_f32_4 angles{0.0f, Pi<v_f32_4::ValueType>() * 0.5f, Pi<v_f32_4::ValueType>(),
                           Pi<v_f32_4::ValueType>() * 1.5f};
      const auto actual = vectorization::sin(angles);

      // sin(0)=0, sin(pi/2)=1, sin(pi)=0, sin(3pi/2)=-1
      Assert::AreEqual(0.0f, x(actual), tolerance, L"sin(0) mismatch", LINE_INFO());
      Assert::AreEqual(1.0f, y(actual), tolerance, L"sin(pi/2) mismatch", LINE_INFO());
      Assert::AreEqual(0.0f, z(actual), tolerance, L"sin(pi) mismatch", LINE_INFO());
      Assert::AreEqual(-1.0f, w(actual), tolerance, L"sin(3pi/2) mismatch", LINE_INFO());
    }

    TEST_METHOD(computesCosAtCriticalAngles) {
      constexpr auto tolerance = 1e-5f;
      const v_f32_4 angles{0.0f, Pi<v_f32_4::ValueType>() * 0.5f, Pi<v_f32_4::ValueType>(),
                           Pi<v_f32_4::ValueType>() * 2.0f};
      const auto actual = vectorization::cos(angles);

      // cos(0)=1, cos(pi/2)=0, cos(pi)=-1, cos(2pi)=1
      Assert::AreEqual(1.0f, x(actual), tolerance, L"cos(0) mismatch", LINE_INFO());
      Assert::AreEqual(0.0f, y(actual), tolerance, L"cos(pi/2) mismatch", LINE_INFO());
      Assert::AreEqual(-1.0f, z(actual), tolerance, L"cos(pi) mismatch", LINE_INFO());
      Assert::AreEqual(1.0f, w(actual), tolerance, L"cos(2pi) mismatch", LINE_INFO());
    }

    TEST_METHOD(sinAndCosKeepTheirAccuracyAtLargeAngles) {
      // the range reduction subtracts a multiple of pi / 4 in three parts, in this order: reordered, the error grows
      // with the angle (2e-4 at 8000)
      // from -8000 by 1.37 each up to 8000
      auto angle = -8000.0f;
      for (auto step = 0; step < 11679; ++step, angle += 1.37f) {
        const auto expectedSin = static_cast<Float_32>(std::sin(static_cast<double>(angle)));
        const auto expectedCos = static_cast<Float_32>(std::cos(static_cast<double>(angle)));
        v_f32_4 sines, cosines;
        sincos(v_f32_4(angle), sines, cosines);

        const auto message = MessageFormat::forFunction(0, angle, "expected sin ", expectedSin, ", cos ", expectedCos);
        Assert::AreEqual(expectedSin, x(vectorization::sin(v_f32_4(angle))), 2e-7f, message.c_str(), LINE_INFO());
        Assert::AreEqual(expectedCos, x(vectorization::cos(v_f32_4(angle))), 2e-7f, message.c_str(), LINE_INFO());
        Assert::AreEqual(expectedSin, x(sines), 2e-7f, message.c_str(), LINE_INFO());
        Assert::AreEqual(expectedCos, x(cosines), 2e-7f, message.c_str(), LINE_INFO());
      }
    }

    TEST_METHOD(sinKeepsItsRelativeAccuracyNextToPi) {
      // from -0.01 by 1.1e-4 each up to 0.01
      auto distance = -0.01f;
      for (auto step = 0; step < 182; ++step, distance += 1.1e-4f) {
        const auto angle = Pi<Float_32>() + distance;
        const auto expected = static_cast<Float_32>(std::sin(static_cast<double>(angle)));
        const auto actual = x(vectorization::sin(v_f32_4(angle)));

        const auto message = MessageFormat::forFunction(0, angle, "sin mismatch ", actual, " !~~ ", expected);
        Assert::AreEqual(expected, actual, 1e-5f * std::abs(expected), message.c_str(), LINE_INFO());
      }
    }

    TEST_METHOD(sinIsOddSymmetric) {
      // sin(-x) == -sin(x)
      constexpr auto tolerance = 1e-5f;
      const auto test = StandardSample::transcendentalFloatConstants<v_f32_4::ValueType>();

      for (auto i = Zero<ASizeT>(); i < test.size(); ++i) {
        const auto testValue = test.at(i);
        const auto positive = vectorization::sin(v_f32_4(testValue));
        const auto negative = vectorization::sin(v_f32_4(-testValue));

        auto message = MessageFormat::forFunction(
            i, testValue, "sin(-x) + sin(x) should be ~0 but ", x(positive + negative), "!=", 0.0f
        );
        Assert::AreEqual(0.0f, x(positive + negative), tolerance, message.c_str(), LINE_INFO());
      }
    }

    TEST_METHOD(cosIsEvenSymmetric) {
      // cos(-x) == cos(x)
      constexpr auto tolerance = 1e-5f;
      const auto test = StandardSample::transcendentalFloatConstants<v_f32_4::ValueType>();

      for (auto i = Zero<ASizeT>(); i < test.size(); ++i) {
        const auto testValue = test.at(i);
        const auto positive = vectorization::cos(v_f32_4(testValue));
        const auto negative = vectorization::cos(v_f32_4(-testValue));

        auto message = MessageFormat::forFunction(
            i, testValue, "cos(-x) - cos(x) should be ~0 but ", x(positive - negative), "!=", 0.0f
        );
        Assert::AreEqual(0.0f, x(positive - negative), tolerance, message.c_str(), LINE_INFO());
      }
    }

    TEST_METHOD(pythagoreanIdentityHolds) {
      // sin^2(x) + cos^2(x) == 1
      constexpr auto tolerance = 1e-5f;
      const auto test = StandardSample::transcendentalFloatConstants<v_f32_4::ValueType>();

      for (auto i = Zero<ASizeT>(); i < test.size(); ++i) {
        const auto testValue = test.at(i);
        const auto s = vectorization::sin(v_f32_4(testValue));
        const auto c = vectorization::cos(v_f32_4(testValue));
        const auto identity = s * s + c * c;

        auto message =
            MessageFormat::forFunction(i, testValue, "sin^2+cos^2 should be ~1 but ", x(identity), "!=", 1.0f);
        Assert::AreEqual(1.0f, x(identity), tolerance, message.c_str(), LINE_INFO());
      }
    }

    TEST_METHOD(sincosOutputsMatchIndividualSinAndCos) {
      constexpr auto tolerance = 1e-6f;
      const v_f32_4 angles{0.3f, 1.2f, 2.7f, -0.5f};

      v_f32_4 actualSin;
      v_f32_4 actualCos;
      vectorization::sincos(angles, actualSin, actualCos);

      const auto expectedSin = vectorization::sin(angles);
      const auto expectedCos = vectorization::cos(angles);

      Assert::AreEqual(x(expectedSin), x(actualSin), tolerance, L"sincos sin.x mismatch", LINE_INFO());
      Assert::AreEqual(y(expectedSin), y(actualSin), tolerance, L"sincos sin.y mismatch", LINE_INFO());
      Assert::AreEqual(z(expectedSin), z(actualSin), tolerance, L"sincos sin.z mismatch", LINE_INFO());
      Assert::AreEqual(w(expectedSin), w(actualSin), tolerance, L"sincos sin.w mismatch", LINE_INFO());

      Assert::AreEqual(x(expectedCos), x(actualCos), tolerance, L"sincos cos.x mismatch", LINE_INFO());
      Assert::AreEqual(y(expectedCos), y(actualCos), tolerance, L"sincos cos.y mismatch", LINE_INFO());
      Assert::AreEqual(z(expectedCos), z(actualCos), tolerance, L"sincos cos.z mismatch", LINE_INFO());
      Assert::AreEqual(w(expectedCos), w(actualCos), tolerance, L"sincos cos.w mismatch", LINE_INFO());
    }

    TEST_METHOD(computesSin3) {
      // sin3 computes sin for X,Y,Z and preserves W from input
      constexpr auto tolerance = 1e-5f;
      const v_f32_4 given{0.0f, Pi<v_f32_4::ValueType>() * 0.5f, Pi<v_f32_4::ValueType>(), 999.0f};
      const auto actual = sin3(given);

      Assert::AreEqual(0.0f, x(actual), tolerance, L"X mismatch", LINE_INFO());
      Assert::AreEqual(1.0f, y(actual), tolerance, L"Y mismatch", LINE_INFO());
      Assert::AreEqual(0.0f, z(actual), tolerance, L"Z mismatch", LINE_INFO());
      Assert::AreEqual(999.0f, w(actual), L"W should be preserved from input", LINE_INFO());
    }

    TEST_METHOD(computesCos3) {
      // cos3 computes cos for X,Y,Z and preserves W from input
      constexpr auto tolerance = 1e-5f;
      const v_f32_4 given{0.0f, Pi<v_f32_4::ValueType>() * 0.5f, Pi<v_f32_4::ValueType>(), 999.0f};
      const auto actual = cos3(given);

      Assert::AreEqual(1.0f, x(actual), tolerance, L"X mismatch", LINE_INFO());
      Assert::AreEqual(0.0f, y(actual), tolerance, L"Y mismatch", LINE_INFO());
      Assert::AreEqual(-1.0f, z(actual), tolerance, L"Z mismatch", LINE_INFO());
      Assert::AreEqual(999.0f, w(actual), L"W should be preserved from input", LINE_INFO());
    }
  };
}
