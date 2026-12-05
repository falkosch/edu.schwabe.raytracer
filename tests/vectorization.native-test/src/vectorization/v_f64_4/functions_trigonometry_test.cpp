#include "vectorization_tests.h"

#include <sstream>

namespace vectorization::test {
  TEST_CLASS(v_f64_4_FunctionsTrigonometryTest) {
  public:
    TEST_METHOD(computesSinAtZero) {
      const v_f64_4 zero{0.0, 0.0, 0.0, 0.0};
      const auto result = vectorization::sin(zero);
      Assert::AreEqual(0.0, x(result), 1e-10, L"sin(0) X mismatch", LINE_INFO());
      Assert::AreEqual(0.0, y(result), 1e-10, L"sin(0) Y mismatch", LINE_INFO());
      Assert::AreEqual(0.0, z(result), 1e-10, L"sin(0) Z mismatch", LINE_INFO());
      Assert::AreEqual(0.0, w(result), 1e-10, L"sin(0) W mismatch", LINE_INFO());
    }

    TEST_METHOD(computesCosAtZero) {
      const v_f64_4 zero{0.0, 0.0, 0.0, 0.0};
      const auto result = vectorization::cos(zero);
      Assert::AreEqual(1.0, x(result), 1e-10, L"cos(0) X mismatch", LINE_INFO());
      Assert::AreEqual(1.0, y(result), 1e-10, L"cos(0) Y mismatch", LINE_INFO());
      Assert::AreEqual(1.0, z(result), 1e-10, L"cos(0) Z mismatch", LINE_INFO());
      Assert::AreEqual(1.0, w(result), 1e-10, L"cos(0) W mismatch", LINE_INFO());
    }

    TEST_METHOD(computesExpAtZero) {
      const v_f64_4 zero{0.0, 0.0, 0.0, 0.0};
      const auto result = vectorization::exp(zero);
      Assert::AreEqual(1.0, x(result), 1e-10, L"exp(0) X mismatch", LINE_INFO());
      Assert::AreEqual(1.0, y(result), 1e-10, L"exp(0) Y mismatch", LINE_INFO());
      Assert::AreEqual(1.0, z(result), 1e-10, L"exp(0) Z mismatch", LINE_INFO());
      Assert::AreEqual(1.0, w(result), 1e-10, L"exp(0) W mismatch", LINE_INFO());
    }

    TEST_METHOD(computesLogAtOne) {
      const v_f64_4 one{1.0, 1.0, 1.0, 1.0};
      const auto result = vectorization::log(one);
      Assert::AreEqual(0.0, x(result), 1e-10, L"log(1) X mismatch", LINE_INFO());
      Assert::AreEqual(0.0, y(result), 1e-10, L"log(1) Y mismatch", LINE_INFO());
      Assert::AreEqual(0.0, z(result), 1e-10, L"log(1) Z mismatch", LINE_INFO());
      Assert::AreEqual(0.0, w(result), 1e-10, L"log(1) W mismatch", LINE_INFO());
    }

    TEST_METHOD(computesPow) {
      const v_f64_4 base{2.0, 3.0, 4.0, 10.0};
      const v_f64_4 exponent{3.0, 2.0, 0.5, 1.0};
      const auto result = pow(base, exponent);
      // 2^3=8, 3^2=9, 4^0.5=2, 10^1=10
      Assert::AreEqual(8.0, x(result), 1e-10, L"pow X mismatch", LINE_INFO());
      Assert::AreEqual(9.0, y(result), 1e-10, L"pow Y mismatch", LINE_INFO());
      Assert::AreEqual(2.0, z(result), 1e-10, L"pow Z mismatch", LINE_INFO());
      Assert::AreEqual(10.0, w(result), 1e-10, L"pow W mismatch", LINE_INFO());

      // scalar exponent
      const auto result2 = pow(v_f64_4{1.0, 2.0, 3.0, 4.0}, 2.0);
      Assert::AreEqual(1.0, x(result2), 1e-10, L"pow(scalar) X mismatch", LINE_INFO());
      Assert::AreEqual(4.0, y(result2), 1e-10, L"pow(scalar) Y mismatch", LINE_INFO());
      Assert::AreEqual(9.0, z(result2), 1e-10, L"pow(scalar) Z mismatch", LINE_INFO());
      Assert::AreEqual(16.0, w(result2), 1e-10, L"pow(scalar) W mismatch", LINE_INFO());
    }

    TEST_METHOD(computesSincos) {
      const v_f64_4 angles{0.0, Pi<Float_64>() * 0.5, Pi<Float_64>(), Pi<Float_64>() * 2.0};
      v_f64_4 outSin;
      v_f64_4 outCos;
      vectorization::sincos(angles, outSin, outCos);

      // sin: 0, 1, 0, 0
      Assert::AreEqual(0.0, x(outSin), 1e-10, L"sincos sin(0) mismatch", LINE_INFO());
      Assert::AreEqual(1.0, y(outSin), 1e-10, L"sincos sin(pi/2) mismatch", LINE_INFO());
      Assert::AreEqual(0.0, z(outSin), 1e-10, L"sincos sin(pi) mismatch", LINE_INFO());
      Assert::AreEqual(0.0, w(outSin), 1e-10, L"sincos sin(2pi) mismatch", LINE_INFO());

      // cos: 1, 0, -1, 1
      Assert::AreEqual(1.0, x(outCos), 1e-10, L"sincos cos(0) mismatch", LINE_INFO());
      Assert::AreEqual(0.0, y(outCos), 1e-10, L"sincos cos(pi/2) mismatch", LINE_INFO());
      Assert::AreEqual(-1.0, z(outCos), 1e-10, L"sincos cos(pi) mismatch", LINE_INFO());
      Assert::AreEqual(1.0, w(outCos), 1e-10, L"sincos cos(2pi) mismatch", LINE_INFO());
    }

    TEST_METHOD(cbrtMatchesStdCbrtOverTheBinades) {
      // from 1e-300 by 1.73 % each up to 1e300
      auto value = 1e-300;
      for (auto step = 0; step < 80548; ++step, value *= 1.0173) {
        const auto actual = cbrt(v_f64_4(value, -value, 8.0 * value, 0.0));
        const auto expected = std::cbrt(value);
        const auto tolerance = 5e-16 * expected;
        const auto message = (std::wostringstream{} << L"cbrt of " << value).str();
        Assert::AreEqual(expected, x(actual), tolerance, message.c_str(), LINE_INFO());
        Assert::AreEqual(-x(actual), y(actual), L"odd", LINE_INFO());
        Assert::AreEqual(2.0 * expected, z(actual), 2.0 * tolerance, L"of the eightfold value", LINE_INFO());
        Assert::AreEqual(0.0, w(actual), L"of 0", LINE_INFO());
      }
    }

    TEST_METHOD(atan2MatchesStdAtan2AroundTheCircle) {
      // every 0.3 degrees at several radii, the axes and the diagonals among them, mirrored at the axes
      for (const auto radius : {1e-100, 1.0, 250.0}) {
        for (auto step = 0; step <= 300; ++step) {
          const auto angle = static_cast<Float_64>(step) * (Pi<Float_64>() / 600.0);
          const auto px = radius * std::cos(angle);
          const auto py = radius * std::sin(angle);
          const v_f64_4 xs(px, -px, px, -px);
          const v_f64_4 ys(py, py, -py, -py);
          const auto actual = atan2(xs, ys);
          for (auto i = Zero<ASizeT>(); i < v_f64_4::SIZE; ++i) {
            const auto message = (std::wostringstream{} << L"atan2 of " << xs[i] << L", " << ys[i]).str();
            // -0 + 0 is 0: a negative zero counts as zero
            Assert::AreEqual(std::atan2(ys[i] + 0.0, xs[i]), actual[i], 1e-15, message.c_str(), LINE_INFO());
          }
        }
      }
    }

    TEST_METHOD(atan2OfTheAxesAndTheOrigin) {
      const auto actual = atan2(v_f64_4(2.0, 0.0, -2.0, 0.0), v_f64_4(0.0, 3.0, 0.0, -3.0));
      Assert::AreEqual(0.0, x(actual), L"+x", LINE_INFO());
      Assert::AreEqual(Pi<Float_64>() * 0.5, y(actual), 1e-15, L"+y", LINE_INFO());
      Assert::AreEqual(Pi<Float_64>(), z(actual), 1e-15, L"-x", LINE_INFO());
      Assert::AreEqual(-Pi<Float_64>() * 0.5, w(actual), 1e-15, L"-y", LINE_INFO());
      Assert::AreEqual(0.0, x(atan2(Zero<v_f64_4>(), Zero<v_f64_4>())), L"the origin", LINE_INFO());
    }

    TEST_METHOD(computesLog3) {
      const v_f64_4 given{std::exp(1.0), std::exp(2.0), std::exp(3.0), 999.0};
      const auto result = log3(given);
      // log3 computes log for X,Y,Z and preserves W from input
      Assert::AreEqual(1.0, x(result), 0.001, L"X mismatch", LINE_INFO());
      Assert::AreEqual(2.0, y(result), 0.001, L"Y mismatch", LINE_INFO());
      Assert::AreEqual(3.0, z(result), 0.001, L"Z mismatch", LINE_INFO());
      Assert::AreEqual(999.0, w(result), L"W should be preserved from input", LINE_INFO());
    }

    TEST_METHOD(computesExp3) {
      const v_f64_4 given{0.0, 1.0, 2.0, 999.0};
      const auto result = exp3(given);
      // exp3 computes exp for X,Y,Z and preserves W from input
      Assert::AreEqual(1.0, x(result), 0.001, L"X mismatch", LINE_INFO());
      Assert::AreEqual(std::exp(1.0), y(result), 0.01, L"Y mismatch", LINE_INFO());
      Assert::AreEqual(std::exp(2.0), z(result), 0.01, L"Z mismatch", LINE_INFO());
      Assert::AreEqual(999.0, w(result), L"W should be preserved from input", LINE_INFO());
    }

    TEST_METHOD(computesPow3) {
      const v_f64_4 base{2.0, 3.0, 4.0, 999.0};
      const v_f64_4 exponent{3.0, 2.0, 0.5, 999.0};
      const auto result = pow3(base, exponent);
      // pow3 computes pow for X,Y,Z and preserves W from base
      Assert::AreEqual(8.0, x(result), 0.01, L"X mismatch", LINE_INFO());
      Assert::AreEqual(9.0, y(result), 0.01, L"Y mismatch", LINE_INFO());
      Assert::AreEqual(2.0, z(result), 0.01, L"Z mismatch", LINE_INFO());
      Assert::AreEqual(999.0, w(result), L"W should be preserved from base", LINE_INFO());
    }

    TEST_METHOD(computesPow3WithScalarExponent) {
      const v_f64_4 base{1.0, 2.0, 3.0, 999.0};
      const auto result = pow3(base, 2.0);
      // pow3 computes pow for X,Y,Z and preserves W from base
      Assert::AreEqual(1.0, x(result), 0.01, L"X mismatch", LINE_INFO());
      Assert::AreEqual(4.0, y(result), 0.01, L"Y mismatch", LINE_INFO());
      Assert::AreEqual(9.0, z(result), 0.01, L"Z mismatch", LINE_INFO());
      Assert::AreEqual(999.0, w(result), L"W should be preserved from base", LINE_INFO());
    }

    TEST_METHOD(computesSin3) {
      // sin3 computes sin for X,Y,Z and preserves W from input
      constexpr auto tolerance = 1e-5;
      const v_f64_4 given{0.0, Pi<v_f64_4::ValueType>() * 0.5, Pi<v_f64_4::ValueType>(), 999.0};
      const auto actual = sin3(given);

      Assert::AreEqual(0.0, x(actual), tolerance, L"X mismatch", LINE_INFO());
      Assert::AreEqual(1.0, y(actual), tolerance, L"Y mismatch", LINE_INFO());
      Assert::AreEqual(0.0, z(actual), tolerance, L"Z mismatch", LINE_INFO());
      Assert::AreEqual(999.0, w(actual), L"W should be preserved from input", LINE_INFO());
    }

    TEST_METHOD(computesCos3) {
      // cos3 computes cos for X,Y,Z and preserves W from input
      constexpr auto tolerance = 1e-5;
      const v_f64_4 given{0.0, Pi<v_f64_4::ValueType>() * 0.5, Pi<v_f64_4::ValueType>(), 999.0};
      const auto actual = cos3(given);

      Assert::AreEqual(1.0, x(actual), tolerance, L"X mismatch", LINE_INFO());
      Assert::AreEqual(0.0, y(actual), tolerance, L"Y mismatch", LINE_INFO());
      Assert::AreEqual(-1.0, z(actual), tolerance, L"Z mismatch", LINE_INFO());
      Assert::AreEqual(999.0, w(actual), L"W should be preserved from input", LINE_INFO());
    }
  };
}
