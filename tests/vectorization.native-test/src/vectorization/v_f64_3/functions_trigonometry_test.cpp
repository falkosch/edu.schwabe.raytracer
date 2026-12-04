#include "vectorization_tests.h"

namespace vectorization::test {
  TEST_CLASS(v_f64_3_FunctionsTrigonometryTest) {
  public:
    static constexpr Float_64 Tolerance = 1e-5;

    static void assertComponents(
        const Float_64 expectedX, const Float_64 expectedY, const Float_64 expectedZ, const v_f64_3 &actual,
        const Float_64 tolerance = Tolerance
    ) {
      Assert::AreEqual(expectedX, x(actual), tolerance, L"X mismatch", LINE_INFO());
      Assert::AreEqual(expectedY, y(actual), tolerance, L"Y mismatch", LINE_INFO());
      Assert::AreEqual(expectedZ, z(actual), tolerance, L"Z mismatch", LINE_INFO());
    }

    TEST_METHOD(computesLog) {
      const v_f64_3 v{1.0, 2.718281828, 10.0};
      assertComponents(0.0, 1.0, std::log(10.0), log(v));
    }

    TEST_METHOD(computesExp) {
      const v_f64_3 v{0.0, 1.0, -2.0};
      assertComponents(1.0, std::exp(1.0), std::exp(-2.0), exp(v));
    }

    TEST_METHOD(expInvertsLog) {
      const v_f64_3 v{0.5, 3.0, 42.0};
      assertComponents(0.5, 3.0, 42.0, exp(log(v)), 1e-4);
    }

    TEST_METHOD(computesPowWithVectorExponent) {
      const v_f64_3 v{2.0, 3.0, 4.0};
      const v_f64_3 exponent{3.0, 2.0, 0.5};
      assertComponents(8.0, 9.0, 2.0, pow(v, exponent));
    }

    TEST_METHOD(computesPowWithScalarExponent) {
      const v_f64_3 v{2.0, 3.0, 4.0};
      assertComponents(4.0, 9.0, 16.0, pow(v, 2.0));
    }

    TEST_METHOD(powOfZeroFollowsTheExponentsSign) {
      const auto result = pow(Zero<v_f64_3>(), v_f64_3{2.0, 0.0, -1.0});
      Assert::AreEqual(0.0, x(result), L"0^2", LINE_INFO());
      Assert::AreEqual(1.0, y(result), L"0^0", LINE_INFO());
      Assert::AreEqual(Infinity<Float_64>(), z(result), L"0^-1", LINE_INFO());
    }

    TEST_METHOD(computesAtan2) {
      const v_f64_3 px{1.0, -1.0, 0.0};
      const v_f64_3 py{1.0, 1.0, -2.0};
      assertComponents(Pi<Float_64>() * 0.25, Pi<Float_64>() * 0.75, -Pi<Float_64>() * 0.5, atan2(px, py), 1e-6);
    }

    TEST_METHOD(computesSin) {
      const v_f64_3 v{0.0, Pi<Float_64>() * 0.5, -Pi<Float_64>() / 6.0};
      assertComponents(0.0, 1.0, -0.5, sin(v));
    }

    TEST_METHOD(computesCos) {
      const v_f64_3 v{0.0, Pi<Float_64>(), Pi<Float_64>() / 3.0};
      assertComponents(1.0, -1.0, 0.5, cos(v));
    }

    TEST_METHOD(computesSinAndCosTogether) {
      const v_f64_3 v{0.3, -1.2, 2.5};
      v_f64_3 s;
      v_f64_3 c;
      sincos(v, s, c);
      assertComponents(std::sin(0.3), std::sin(-1.2), std::sin(2.5), s);
      assertComponents(std::cos(0.3), std::cos(-1.2), std::cos(2.5), c);
    }

    TEST_METHOD(fourthLaneDoesNotChangeTheComponents) {
      const v_f64_3 clean{0.3, 1.2, 2.5};
      const v_f64_3 dirty{v_f64_4(0.3, 1.2, 2.5, NotANumber<Float_64>()).components};

      assertComponents(x(sin(clean)), y(sin(clean)), z(sin(clean)), sin(dirty), 0.0);
      assertComponents(x(cos(clean)), y(cos(clean)), z(cos(clean)), cos(dirty), 0.0);
      assertComponents(x(log(clean)), y(log(clean)), z(log(clean)), log(dirty), 0.0);
      assertComponents(x(exp(clean)), y(exp(clean)), z(exp(clean)), exp(dirty), 0.0);
      assertComponents(x(pow(clean, 2.0)), y(pow(clean, 2.0)), z(pow(clean, 2.0)), pow(dirty, 2.0), 0.0);
      assertComponents(x(pow(clean, clean)), y(pow(clean, clean)), z(pow(clean, clean)), pow(dirty, dirty), 0.0);
    }
  };
}
