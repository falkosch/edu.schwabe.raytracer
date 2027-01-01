#include "vectorization_tests.h"

namespace vectorization::test {
  TEST_CLASS(v_f32_3_FunctionsTrigonometryTest) {
  public:
    static constexpr Float_32 Tolerance = 1e-5f;

    static void assertComponents(
        const Float_32 expectedX, const Float_32 expectedY, const Float_32 expectedZ, const v_f32_3 &actual,
        const Float_32 tolerance = Tolerance
    ) {
      Assert::AreEqual(expectedX, x(actual), tolerance, L"X mismatch", LINE_INFO());
      Assert::AreEqual(expectedY, y(actual), tolerance, L"Y mismatch", LINE_INFO());
      Assert::AreEqual(expectedZ, z(actual), tolerance, L"Z mismatch", LINE_INFO());
    }

    TEST_METHOD(computesLog) {
      const v_f32_3 v{1.0f, 2.718281828f, 10.0f};
      assertComponents(0.0f, 1.0f, std::log(10.0f), log(v));
    }

    TEST_METHOD(computesExp) {
      const v_f32_3 v{0.0f, 1.0f, -2.0f};
      assertComponents(1.0f, std::exp(1.0f), std::exp(-2.0f), exp(v));
    }

    TEST_METHOD(expInvertsLog) {
      const v_f32_3 v{0.5f, 3.0f, 42.0f};
      assertComponents(0.5f, 3.0f, 42.0f, exp(log(v)), 1e-4f);
    }

    TEST_METHOD(computesPowWithVectorExponent) {
      const v_f32_3 v{2.0f, 3.0f, 4.0f};
      const v_f32_3 exponent{3.0f, 2.0f, 0.5f};
      assertComponents(8.0f, 9.0f, 2.0f, pow(v, exponent));
    }

    TEST_METHOD(computesPowWithScalarExponent) {
      const v_f32_3 v{2.0f, 3.0f, 4.0f};
      assertComponents(4.0f, 9.0f, 16.0f, pow(v, 2.0f));
    }

    TEST_METHOD(powOfZeroFollowsTheExponentsSign) {
      const auto result = pow(opaque(Zero<v_f32_3>()), opaque(v_f32_3{2.0f, 0.0f, -1.0f}));
      Assert::AreEqual(0.0f, x(result), L"0^2", LINE_INFO());
      Assert::AreEqual(1.0f, y(result), L"0^0", LINE_INFO());
      Assert::AreEqual(Infinity<Float_32>(), z(result), L"0^-1", LINE_INFO());
    }

    TEST_METHOD(computesAtan2) {
      const v_f32_3 px{1.0f, -1.0f, 0.0f};
      const v_f32_3 py{1.0f, 1.0f, -2.0f};
      assertComponents(Pi<Float_32>() * 0.25f, Pi<Float_32>() * 0.75f, -Pi<Float_32>() * 0.5f, atan2(px, py), 1e-6f);
    }

    TEST_METHOD(computesSin) {
      const v_f32_3 v{0.0f, Pi<Float_32>() * 0.5f, -Pi<Float_32>() / 6.0f};
      assertComponents(0.0f, 1.0f, -0.5f, sin(v));
    }

    TEST_METHOD(computesCos) {
      const v_f32_3 v{0.0f, Pi<Float_32>(), Pi<Float_32>() / 3.0f};
      assertComponents(1.0f, -1.0f, 0.5f, cos(v));
    }

    TEST_METHOD(computesSinAndCosTogether) {
      const v_f32_3 v{0.3f, -1.2f, 2.5f};
      v_f32_3 s;
      v_f32_3 c;
      sincos(v, s, c);
      assertComponents(std::sin(0.3f), std::sin(-1.2f), std::sin(2.5f), s);
      assertComponents(std::cos(0.3f), std::cos(-1.2f), std::cos(2.5f), c);
    }

    TEST_METHOD(fourthLaneDoesNotChangeTheComponents) {
      const v_f32_3 clean{0.3f, 1.2f, 2.5f};
      const v_f32_3 dirty{_mm_set_ps(NotANumber<Float_32>(), 2.5f, 1.2f, 0.3f)};

      assertComponents(x(sin(clean)), y(sin(clean)), z(sin(clean)), sin(dirty), 0.0f);
      assertComponents(x(cos(clean)), y(cos(clean)), z(cos(clean)), cos(dirty), 0.0f);
      assertComponents(x(log(clean)), y(log(clean)), z(log(clean)), log(dirty), 0.0f);
      assertComponents(x(exp(clean)), y(exp(clean)), z(exp(clean)), exp(dirty), 0.0f);
      assertComponents(x(pow(clean, 2.0f)), y(pow(clean, 2.0f)), z(pow(clean, 2.0f)), pow(dirty, 2.0f), 0.0f);
      assertComponents(
          x(pow(clean, clean)), y(pow(clean, clean)), z(pow(clean, clean)), pow(dirty, dirty), 0.0f
      );
    }
  };
}
