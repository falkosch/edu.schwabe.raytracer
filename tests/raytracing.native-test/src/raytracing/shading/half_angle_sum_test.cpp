#include "raytracing_tests.h"

#include <raytracing/shading/half_angle_sum.h>

#include <cmath>

namespace raytracer::test {
  TEST_CLASS(HalfAngleSumTest) {
    static void check(const double a, const double b, const wchar_t *const message) {
      const auto half = halfAngleSum(
          Float4(static_cast<Float>(std::sin(a)), static_cast<Float>(std::sin(b)), Zero<Float>(), Zero<Float>())
      );
      const auto expected = std::max(a + b, 0.0) / 2;
      // the sines tell angles near pi / 2 only to the root of their rounding
      constexpr auto Tolerance = static_cast<Float>(1e-3);
      Assert::AreEqual(static_cast<Float>(std::cos(expected)), x(half), Tolerance, message, LINE_INFO());
      Assert::AreEqual(static_cast<Float>(std::sin(expected)), y(half), Tolerance, message, LINE_INFO());
      Assert::AreEqual(Zero<Float>(), z(half), message, LINE_INFO());
      Assert::AreEqual(Zero<Float>(), w(half), message, LINE_INFO());
    }

  public:
    TEST_METHOD(matchesTheAnglesOverTheirRange) {
      constexpr auto Steps = 64;
      const auto quarterTurn = std::acos(0.0);
      for (auto i = 0; i <= Steps; ++i) {
        for (auto j = 0; j <= Steps; ++j) {
          // the first angle from -pi / 2 to pi / 2, the second one from 0 to pi / 2
          check(quarterTurn * (2.0 * i / Steps - 1), quarterTurn * j / Steps, L"grid");
        }
      }
    }

    TEST_METHOD(smallSumsKeepTheirSine) {
      // a sphere just above the horizon: the half angle's sine isn't lost to cancellation
      const auto half = halfAngleSum(
          Float4(static_cast<Float>(-0.25), static_cast<Float>(0.2501), Zero<Float>(), Zero<Float>())
      );
      const auto expected = (std::asin(-0.25) + std::asin(0.2501)) / 2;
      Assert::AreEqual(
          static_cast<Float>(std::sin(expected)), y(half), static_cast<Float>(1e-7), L"sine", LINE_INFO()
      );
    }

    TEST_METHOD(negativeSumIsTheAngleZero) {
      const auto half = halfAngleSum(
          Float4(static_cast<Float>(-0.5), static_cast<Float>(0.25), Zero<Float>(), Zero<Float>())
      );
      Assert::AreEqual(One<Float>(), x(half), L"cosine", LINE_INFO());
      Assert::AreEqual(Zero<Float>(), y(half), L"sine", LINE_INFO());
    }

    TEST_METHOD(bothAnglesAtAQuarterTurn) {
      const auto half = halfAngleSum(Float4(One<Float>(), One<Float>(), Zero<Float>(), Zero<Float>()));
      Assert::AreEqual(Zero<Float>(), x(half), static_cast<Float>(1e-6), L"cosine", LINE_INFO());
      Assert::AreEqual(One<Float>(), y(half), static_cast<Float>(1e-6), L"sine", LINE_INFO());
    }
  };
}
