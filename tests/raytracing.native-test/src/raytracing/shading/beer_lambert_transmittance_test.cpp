#include "raytracing_tests.h"

#include <raytracing/common/float_array.h>
#include <raytracing/shading/beer_lambert_transmittance.h>

#include <cmath>
#include <limits>

namespace raytracer::test {
  // beerLambertTransmittance, as raytracing/Raytracer.cpp::traceTransmission and SceneShader::transmitShadowRay use it:
  //   fractionTransmitted = exp(-depth / transmittance)
  // where transmittance is a per-wavelength "absorption length" parameter (large = transparent).

  TEST_CLASS(BeerLambertTransmittanceTest) {
  public:
    TEST_METHOD(zeroDistanceGivesUnitTransmittance) {
      const auto t = beerLambertTransmittance(Zero<Float8>(), One<Float8>());

      Assert::AreEqual(One<Float>(), x1(t), static_cast<Float>(1e-6), L"zero distance lane 0", LINE_INFO());
      Assert::AreEqual(One<Float>(), x4(t), static_cast<Float>(1e-6), L"zero distance lane 3", LINE_INFO());
      Assert::AreEqual(One<Float>(), x8(t), static_cast<Float>(1e-6), L"zero distance lane 7", LINE_INFO());
    }

    TEST_METHOD(largeDistanceApproachesZero) {
      const auto t = beerLambertTransmittance(Float8(static_cast<Float>(50)), One<Float8>());

      Assert::AreEqual(Zero<Float>(), x1(t), static_cast<Float>(1e-6), L"large distance lane 0 ~ 0", LINE_INFO());
      Assert::AreEqual(Zero<Float>(), x4(t), static_cast<Float>(1e-6), L"large distance lane 3 ~ 0", LINE_INFO());
      Assert::AreEqual(Zero<Float>(), x8(t), static_cast<Float>(1e-6), L"large distance lane 7 ~ 0", LINE_INFO());
    }

    TEST_METHOD(unitDistanceOverUnitTransmittanceGivesEInverse) {
      const auto t = beerLambertTransmittance(One<Float8>(), One<Float8>());

      const Float expected = std::exp(NegativeOne<Float>());
      Assert::AreEqual(expected, x1(t), static_cast<Float>(1e-5), L"lane 0 = 1/e", LINE_INFO());
      Assert::AreEqual(expected, x8(t), static_cast<Float>(1e-5), L"lane 7 = 1/e", LINE_INFO());
    }

    TEST_METHOD(perWavelengthIndependence) {
      // Different transmittance per wavelength: lanes 0 and 2 pass through (large), lane 1 absorbs (small)
      const Float8 transmittance{
          static_cast<Float>(100),
          Half<Float>(),
          static_cast<Float>(100),
          One<Float>(),
          One<Float>(),
          One<Float>(),
          One<Float>(),
          One<Float>()
      };
      const auto t = beerLambertTransmittance(One<Float8>(), transmittance);

      Assert::IsTrue(x1(t) > static_cast<Float>(0.99), L"lane 0 transmits", LINE_INFO());
      Assert::IsTrue(x2(t) < static_cast<Float>(0.2), L"lane 1 absorbs", LINE_INFO());
      Assert::IsTrue(x3(t) > static_cast<Float>(0.99), L"lane 2 transmits", LINE_INFO());
    }

    TEST_METHOD(monotonicDecayWithDistance) {
      const Float8 transmittance(Two<Float8>());
      const auto t1 = beerLambertTransmittance(Half<Float8>(), transmittance);
      const auto t2 = beerLambertTransmittance(One<Float8>(), transmittance);
      const auto t3 = beerLambertTransmittance(Two<Float8>(), transmittance);

      Assert::IsTrue(x1(t1) > x1(t2), L"transmittance decays with distance (1)", LINE_INFO());
      Assert::IsTrue(x1(t2) > x1(t3), L"transmittance decays with distance (2)", LINE_INFO());
    }

    TEST_METHOD(largeTransmittanceCoefficientGivesUnit) {
      // Very large transmittance means almost no absorption
      const auto t = beerLambertTransmittance(One<Float8>(), Float8(static_cast<Float>(1e6)));

      Assert::AreEqual(One<Float>(), x1(t), static_cast<Float>(1e-5), L"huge transmittance ~ 1", LINE_INFO());
    }

    TEST_METHOD(transmittanceAlwaysInUnitRange) {
      // Sweep depths and transmittances; result must stay in [0, 1]
      for (Float d : floatArray({0.0, 0.1, 1.0, 10.0, 100.0})) {
        for (Float k : floatArray({0.1, 1.0, 10.0})) {
          const auto t = beerLambertTransmittance(Float8(d), Float8(k));
          Assert::IsTrue(
              x1(t) >= Zero<Float>() && x1(t) <= One<Float>() + static_cast<Float>(1e-6), L"transmittance in [0,1]",
              LINE_INFO()
          );
        }
      }
    }
  };
}
