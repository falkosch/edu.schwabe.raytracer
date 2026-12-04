#include "vectorization_tests.h"

namespace vectorization::test {
  TEST_CLASS(v_f64_8_FunctionsTrigonometryTest) {
  public:
    TEST_METHOD(matchesTheScalarFunctionsLaneByLane) {
      const v_f64_8 v(0.1, 0.5, 1.0, 1.75, 2.5, 3.25, 10.0, 100.0);
      const v_f64_8 exponents(1.0, -2.0, 0.5, 3.0, 0.0, 1.5, -0.25, 2.0);
      assertLanes(
          [&](const ASizeT i) {
            return std::log(v[i]);
          },
          log(v), L"log", LINE_INFO()
      );
      assertLanes(
          [&](const ASizeT i) {
            return std::exp(v[i]);
          },
          exp(v), L"exp", LINE_INFO()
      );
      assertLanes(
          [&](const ASizeT i) {
            return std::sin(v[i]);
          },
          sin(v), L"sin", LINE_INFO()
      );
      assertLanes(
          [&](const ASizeT i) {
            return std::cos(v[i]);
          },
          cos(v), L"cos", LINE_INFO()
      );
      assertLanes(
          [&](const ASizeT i) {
            return std::pow(v[i], exponents[i]);
          },
          pow(v, exponents), L"pow", LINE_INFO()
      );
      assertLanes(
          [&](const ASizeT i) {
            return std::pow(v[i], 2.4);
          },
          pow(v, 2.4), L"pow with a scalar", LINE_INFO()
      );
      v_f64_8 sines, cosines;
      sincos(v, sines, cosines);
      assertLanes(
          [&](const ASizeT i) {
            return std::sin(v[i]);
          },
          sines, L"sincos, sine", LINE_INFO()
      );
      assertLanes(
          [&](const ASizeT i) {
            return std::cos(v[i]);
          },
          cosines, L"sincos, cosine", LINE_INFO()
      );
    }

    TEST_METHOD(takesCubeRootsAndAnglesPerLane) {
      const v_f64_8 x(1.0, 0.0, -1.0, 0.0, 1.0, -1.0, -3.0, 2.0);
      const v_f64_8 y(0.0, 1.0, 0.0, -1.0, 1.0, 1.0, -3.0, -0.5);
      const v_f64_8 v(0.0, 1.0, -8.0, 27.0, 1e-30, -1e30, 2.0, -0.001);
      const auto angles = atan2(x, y);
      const auto roots = cbrt(v);
      for (auto i = Zero<ASizeT>(); i < v_f64_8::SIZE; ++i) {
        Assert::AreEqual(std::atan2(y[i], x[i]), angles[i], 1e-15, L"atan2", LINE_INFO());
        Assert::AreEqual(std::cbrt(v[i]), roots[i], 5e-16 * std::abs(std::cbrt(v[i])), L"cbrt", LINE_INFO());
      }
    }
  };
}
