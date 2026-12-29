#include "vectorization_tests.h"

namespace vectorization::test {
  TEST_CLASS(v_f32_8_FunctionsTrigonometryTest) {
  public:
    TEST_METHOD(sinOfZeroIsZero) {
      const auto r = sin(Zero<v_f32_8>());
      Assert::AreEqual(0.0f, x1(r), 1e-6f, L"sin(0) x1", LINE_INFO());
      Assert::AreEqual(0.0f, x8(r), 1e-6f, L"sin(0) x8", LINE_INFO());
    }

    TEST_METHOD(cosOfZeroIsOne) {
      const auto r = cos(Zero<v_f32_8>());
      Assert::AreEqual(1.0f, x1(r), 1e-6f, L"cos(0) x1", LINE_INFO());
      Assert::AreEqual(1.0f, x8(r), 1e-6f, L"cos(0) x8", LINE_INFO());
    }

    TEST_METHOD(sinOfPiHalfIsOne) {
      const auto piHalf = Pi<v_f32_8>() * v_f32_8(0.5f);
      const auto r = sin(piHalf);
      Assert::AreEqual(1.0f, x1(r), 1e-5f, L"sin(pi/2)", LINE_INFO());
    }

    TEST_METHOD(expOfZeroIsOne) {
      const auto r = exp(Zero<v_f32_8>());
      Assert::AreEqual(1.0f, x1(r), 1e-6f, L"exp(0) x1", LINE_INFO());
      Assert::AreEqual(1.0f, x8(r), 1e-6f, L"exp(0) x8", LINE_INFO());
    }

    TEST_METHOD(logOfOneIsZero) {
      const auto r = log(One<v_f32_8>());
      Assert::AreEqual(0.0f, x1(r), 1e-6f, L"log(1) x1", LINE_INFO());
      Assert::AreEqual(0.0f, x8(r), 1e-6f, L"log(1) x8", LINE_INFO());
    }

    TEST_METHOD(expLogRoundTrip) {
      const v_f32_8 v(0.5f, 1.0f, 1.5f, 2.0f, 2.5f, 3.0f, 3.5f, 4.0f);
      const auto r = log(exp(v));
      Assert::AreEqual(0.5f, x1(r), 1e-5f, L"x1", LINE_INFO());
      Assert::AreEqual(4.0f, x8(r), 1e-5f, L"x8", LINE_INFO());
    }

    TEST_METHOD(powSquares) {
      const v_f32_8 v(1.0f, 2.0f, 3.0f, 4.0f, 5.0f, 6.0f, 7.0f, 8.0f);
      const auto r = pow(v, 2.0f);
      Assert::AreEqual(1.0f, x1(r), 1e-4f, L"1^2", LINE_INFO());
      Assert::AreEqual(4.0f, x2(r), 1e-4f, L"2^2", LINE_INFO());
      Assert::AreEqual(64.0f, x8(r), 1e-3f, L"8^2", LINE_INFO());
    }

    TEST_METHOD(sincosMatchesSeparate) {
      const v_f32_8 v(0.0f, 0.5f, 1.0f, 1.5f, 2.0f, 2.5f, 3.0f, 3.5f);
      v_f32_8 s, c;
      sincos(v, s, c);
      const auto sRef = sin(v);
      const auto cRef = cos(v);
      Assert::AreEqual(x1(sRef), x1(s), 1e-6f, L"sin x1", LINE_INFO());
      Assert::AreEqual(x8(sRef), x8(s), 1e-6f, L"sin x8", LINE_INFO());
      Assert::AreEqual(x1(cRef), x1(c), 1e-6f, L"cos x1", LINE_INFO());
      Assert::AreEqual(x8(cRef), x8(c), 1e-6f, L"cos x8", LINE_INFO());
    }

    TEST_METHOD(powWithVectorExponent) {
      const v_f32_8 base(2.0f);
      const v_f32_8 exp(1.0f, 2.0f, 3.0f, 4.0f, 5.0f, 6.0f, 7.0f, 8.0f);
      const auto r = pow(base, exp);
      Assert::AreEqual(2.0f, x1(r), 1e-3f, L"2^1", LINE_INFO());
      Assert::AreEqual(4.0f, x2(r), 1e-3f, L"2^2", LINE_INFO());
      Assert::AreEqual(256.0f, x8(r), 1e-1f, L"2^8", LINE_INFO());
    }

    TEST_METHOD(powMatchesStdPowLaneWise) {
      const v_f32_8 base(1e-3f, 0.02f, 0.18f, 0.5f, 1.0f, 2.0f, 37.0f, 4096.0f);
      for (const auto exponent : {-1.5f, 0.0f, 1.0f / 2.4f, 0.5f, 2.4f}) {
        const auto r = pow(base, exponent);
        alignas(YMM_ALIGNMENT) Float_32 bases[8];
        alignas(YMM_ALIGNMENT) Float_32 results[8];
        store(base, bases);
        store(r, results);
        for (auto lane = Zero<ASizeT>(); lane < 8; ++lane) {
          const auto expected = std::pow(bases[lane], exponent);
          Assert::AreEqual(expected, results[lane], 1e-5f * expected, L"pow lane", LINE_INFO());
        }
      }
    }

    TEST_METHOD(logFollowsStdLogAtItsLimits) {
      constexpr auto Max = std::numeric_limits<Float_32>::max();
      const auto nan = NotANumber<Float_32>();
      const auto infinite = Infinity<Float_32>();
      const auto r = log(opaque(v_f32_8(0.0f, -0.0f, infinite, Max, nan, -nan, -1.0f, -infinite)));
      Assert::AreEqual(-infinite, x1(r), L"log(0)", LINE_INFO());
      Assert::AreEqual(-infinite, x2(r), L"log(-0)", LINE_INFO());
      Assert::AreEqual(infinite, x3(r), L"log(inf)", LINE_INFO());
      Assert::AreEqual(88.722839f, x4(r), 1e-4f, L"log(max)", LINE_INFO());
      Assert::AreEqual(0b11110000, isNegative(isNaN(r)), L"log of NaN and below 0", LINE_INFO());
    }

    TEST_METHOD(expFollowsStdExpAtItsLimits) {
      const auto nan = NotANumber<Float_32>();
      const auto infinite = Infinity<Float_32>();
      const auto r = exp(opaque(v_f32_8(infinite, 100.0f, 88.0f, 88.72f, -infinite, -100.0f, nan, -nan)));
      Assert::AreEqual(infinite, x1(r), L"exp(inf)", LINE_INFO());
      Assert::AreEqual(infinite, x2(r), L"exp(100)", LINE_INFO());
      Assert::AreEqual(1.0f, x3(r) / std::exp(88.0f), 1e-5f, L"exp(88)", LINE_INFO());
      Assert::AreEqual(infinite, x4(r), L"exp(88.72), 2^n beyond the range", LINE_INFO());
      Assert::AreEqual(0.0f, x5(r), L"exp(-inf)", LINE_INFO());
      Assert::AreEqual(0.0f, x6(r), L"exp(-100)", LINE_INFO());
      Assert::AreEqual(0b11000000, isNegative(isNaN(r)), L"exp(NaN)", LINE_INFO());
    }

    TEST_METHOD(powFollowsItsLimits) {
      const auto nan = NotANumber<Float_32>();
      const auto infinite = Infinity<Float_32>();
      const auto r = pow(
          opaque(v_f32_8(infinite, infinite, infinite, nan, 2.0f, 2.0f, -2.0f, -2.0f)),
          opaque(v_f32_8(2.0f, 0.0f, -1.0f, 2.0f, nan, 3.0f, 0.0f, 2.0f))
      );
      Assert::AreEqual(infinite, x1(r), L"inf^2", LINE_INFO());
      Assert::AreEqual(1.0f, x2(r), L"inf^0", LINE_INFO());
      Assert::AreEqual(0.0f, x3(r), L"inf^-1", LINE_INFO());
      Assert::AreEqual(8.0f, x6(r), 1e-5f, L"2^3", LINE_INFO());
      Assert::AreEqual(0b11011000, isNegative(isNaN(r)), L"NaN^2, 2^NaN, (-2)^0, (-2)^2", LINE_INFO());
    }

    TEST_METHOD(powOfZeroFollowsTheExponentsSign) {
      const auto r = pow(Zero<v_f32_8>(), v_f32_8(2.0f, 0.0f, -1.0f, 0.5f, 1.0f, -0.5f, 0.0f, 3.0f));
      Assert::AreEqual(0.0f, x1(r), L"0^2", LINE_INFO());
      Assert::AreEqual(1.0f, x2(r), L"0^0", LINE_INFO());
      Assert::AreEqual(Infinity<Float_32>(), x3(r), L"0^-1", LINE_INFO());
      Assert::AreEqual(0.0f, x4(r), L"0^0.5", LINE_INFO());
      Assert::AreEqual(Infinity<Float_32>(), x6(r), L"0^-0.5", LINE_INFO());
      Assert::AreEqual(1.0f, x7(r), L"0^0", LINE_INFO());
      Assert::AreEqual(0.0f, x8(r), L"0^3", LINE_INFO());
    }

    TEST_METHOD(atan2MatchesStdAtan2AroundTheCircle) {
      // every 1.5 degrees at several radii, the axes and the diagonals among them
      for (const auto radius : {1e-3f, 1.0f, 250.0f}) {
        for (auto step = -120; step <= 120; ++step) {
          const auto angle = static_cast<Float_32>(step) * (Pi<Float_32>() / 120.0f);
          const auto px = radius * std::cos(angle);
          const auto py = radius * std::sin(angle);
          const auto actual = atan2(v_f32_8(px), v_f32_8(py));
          auto message = MessageFormat::forFunction(0, angle, "atan2 mismatch ", x1(actual), " !~~ ", std::atan2(py, px));
          Assert::AreEqual(std::atan2(py, px), x1(actual), 1e-6f, message.c_str(), LINE_INFO());
          Assert::AreEqual(x1(actual), x8(actual), L"every lane alike", LINE_INFO());
        }
      }
    }

    TEST_METHOD(atan2OfTheAxesAndTheOrigin) {
      Assert::AreEqual(0.0f, x1(atan2(v_f32_8(2.0f), v_f32_8(0.0f))), L"+x", LINE_INFO());
      Assert::AreEqual(Pi<Float_32>() * 0.5f, x1(atan2(v_f32_8(0.0f), v_f32_8(3.0f))), 1e-7f, L"+y", LINE_INFO());
      Assert::AreEqual(Pi<Float_32>(), x1(atan2(v_f32_8(-2.0f), v_f32_8(0.0f))), 1e-7f, L"-x", LINE_INFO());
      Assert::AreEqual(-Pi<Float_32>() * 0.5f, x1(atan2(v_f32_8(0.0f), v_f32_8(-3.0f))), 1e-7f, L"-y", LINE_INFO());
      Assert::AreEqual(0.0f, x1(atan2(v_f32_8(0.0f), v_f32_8(0.0f))), L"the origin", LINE_INFO());
    }

    TEST_METHOD(atan2TakesEachLanesPoint) {
      const v_f32_8 px(1.0f, 0.0f, -1.0f, 0.0f, 1.0f, -1.0f, -3.0f, 2.0f);
      const v_f32_8 py(0.0f, 1.0f, 0.0f, -1.0f, 1.0f, 1.0f, -3.0f, -0.5f);
      alignas(YMM_ALIGNMENT) Float_32 xs[8];
      alignas(YMM_ALIGNMENT) Float_32 ys[8];
      alignas(YMM_ALIGNMENT) Float_32 angles[8];
      store(px, xs);
      store(py, ys);
      store(atan2(px, py), angles);
      for (auto lane = Zero<ASizeT>(); lane < 8; ++lane) {
        Assert::AreEqual(std::atan2(ys[lane], xs[lane]), angles[lane], 1e-6f, L"lane", LINE_INFO());
      }
    }

    TEST_METHOD(cbrtMatchesStdCbrtOverTheBinades) {
      // from 1e-24 by 1.73 % each up to 1e27
      auto value = 1e-24f;
      for (auto step = 0; step < 6847; ++step, value *= 1.0173f) {
        const auto actual = cbrt(v_f32_8(value, -value, 8.0f * value, value, value, 0.0f, -8.0f * value, value));
        const auto expected = std::cbrt(value);
        const auto tolerance = 3e-7f * expected;
        auto message = MessageFormat::forFunction(0, value, "cbrt mismatch ", x1(actual), " !~~ ", expected);
        Assert::AreEqual(expected, x1(actual), tolerance, message.c_str(), LINE_INFO());
        Assert::AreEqual(-x1(actual), x2(actual), L"odd", LINE_INFO());
        Assert::AreEqual(2.0f * expected, x3(actual), 2.0f * tolerance, L"of the eightfold value", LINE_INFO());
        Assert::AreEqual(x1(actual), x5(actual), L"the upper half alike", LINE_INFO());
        Assert::AreEqual(0.0f, x6(actual), L"of 0", LINE_INFO());
        Assert::AreEqual(-2.0f * expected, x7(actual), 2.0f * tolerance, L"the upper half, negative", LINE_INFO());
        Assert::AreEqual(x1(actual), x8(actual), L"the last lane", LINE_INFO());
      }
    }

    TEST_METHOD(sinAndCosKeepTheirAccuracyAtLargeAngles) {
      // the range reduction subtracts a multiple of pi / 4 in three parts, in this order: reordered, the error grows
      // with the angle (2e-4 at 8000)
      // from -8000 by 1.37 each up to 8000
      auto angle = -8000.0f;
      for (auto step = 0; step < 11679; ++step, angle += 1.37f) {
        const auto expectedSin = static_cast<Float_32>(std::sin(static_cast<double>(angle)));
        const auto expectedCos = static_cast<Float_32>(std::cos(static_cast<double>(angle)));
        v_f32_8 sines, cosines;
        sincos(v_f32_8(angle), sines, cosines);

        const auto message = MessageFormat::forFunction(0, angle, "expected sin ", expectedSin, ", cos ", expectedCos);
        Assert::AreEqual(expectedSin, x1(sin(v_f32_8(angle))), 2e-7f, message.c_str(), LINE_INFO());
        Assert::AreEqual(expectedCos, x8(cos(v_f32_8(angle))), 2e-7f, message.c_str(), LINE_INFO());
        Assert::AreEqual(expectedSin, x1(sines), 2e-7f, message.c_str(), LINE_INFO());
        Assert::AreEqual(expectedCos, x8(cosines), 2e-7f, message.c_str(), LINE_INFO());
      }
    }

    TEST_METHOD(sincosOutputCorrectness) {
      const v_f32_8 v(0.0f, 0.5f, 1.0f, 1.5f, 2.0f, 2.5f, 3.0f, 3.5f);
      v_f32_8 s, c;
      sincos(v, s, c);
      Assert::AreEqual(0.0f, x1(s), 1e-6f, L"sin(0)=0", LINE_INFO());
      Assert::AreEqual(1.0f, x1(c), 1e-6f, L"cos(0)=1", LINE_INFO());
      Assert::AreEqual(std::sin(1.0f), x3(s), 1e-5f, L"sin(1)", LINE_INFO());
      Assert::AreEqual(std::cos(1.0f), x3(c), 1e-5f, L"cos(1)", LINE_INFO());
      Assert::AreEqual(std::sin(3.5f), x8(s), 1e-5f, L"sin(3.5)", LINE_INFO());
      Assert::AreEqual(std::cos(3.5f), x8(c), 1e-5f, L"cos(3.5)", LINE_INFO());
    }
  };
}
