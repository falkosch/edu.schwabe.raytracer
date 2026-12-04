#include "vectorization_tests.h"

#include <cmath>

namespace vectorization::test {
  TEST_CLASS(v_f32_2_TrigonometryTest) {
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

    TEST_METHOD(computesLogExpAndPow) {
      assertComponents(0.0f, 1.0f, log(v_f32_2(1.0f, std::exp(1.0f))), Tolerance, L"log");
      assertComponents(1.0f, std::exp(1.0f), exp(v_f32_2(0.0f, 1.0f)), Tolerance, L"exp");
      assertComponents(8.0f, 3.0f, pow(v_f32_2(2.0f, 9.0f), v_f32_2(3.0f, 0.5f)), 1e-4f, L"pow by vector");
      assertComponents(4.0f, 9.0f, pow(v_f32_2(2.0f, 3.0f), 2.0f), 1e-4f, L"pow by scalar");
    }

    TEST_METHOD(computesAtan2SinAndCos) {
      assertComponents(
          Pi<Float_32>() * 0.25f, Pi<Float_32>() * 0.75f, atan2(v_f32_2(1.0f, -1.0f), v_f32_2(1.0f, 1.0f)), 1e-6f,
          L"atan2"
      );
      const v_f32_2 angles{0.0f, Pi<Float_32>() * 0.5f};
      assertComponents(0.0f, 1.0f, sin(angles), 1e-6f, L"sin");
      assertComponents(1.0f, 0.0f, cos(angles), 1e-6f, L"cos");
      v_f32_2 s;
      v_f32_2 c;
      sincos(angles, s, c);
      assertComponents(0.0f, 1.0f, s, 1e-6f, L"sincos sin");
      assertComponents(1.0f, 0.0f, c, 1e-6f, L"sincos cos");
    }

    TEST_METHOD(upperLanesDoNotChangeTheComponents) {
      const auto given = withUpper(0.5f, 2.0f, NotANumber<Float_32>(), -Infinity<Float_32>());
      assertComponents(std::log(0.5f), std::log(2.0f), log(given), Tolerance, L"log");
      assertComponents(std::sin(0.5f), std::sin(2.0f), sin(given), 1e-6f, L"sin");
    }
  };
}
