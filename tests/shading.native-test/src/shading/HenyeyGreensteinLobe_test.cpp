#include "lobe_checks.h"

#include <array>

namespace shading::test {
  TEST_CLASS(HenyeyGreensteinLobeTest) {
    [[nodiscard]] static Float4 direction() {
      return normalize3(Float4(static_cast<Float>(-0.4), static_cast<Float>(0.2), One<Float>(), Zero<Float>()));
    }

  public:
    TEST_METHOD(densityIntegratesToOne) {
      for (const auto g : std::array{static_cast<Float>(-0.6), Zero<Float>(), static_cast<Float>(0.3), static_cast<Float>(0.8)}) {
        const auto lobe = HenyeyGreensteinLobe(direction(), g);
        Assert::AreEqual(
            One<Float>(), densityIntegral(lobe, direction()), static_cast<Float>(5e-3), L"integral", LINE_INFO()
        );
      }
    }

    TEST_METHOD(samplesMatchTheValueAndTheDensity) {
      for (const auto g : std::array{static_cast<Float>(-0.6), Zero<Float>(), static_cast<Float>(0.8)}) {
        const auto lobe = HenyeyGreensteinLobe(direction(), g);
        assertSamplesMatchTheLobe(lobe, static_cast<Float>(2e-3), L"Henyey-Greenstein", anyDirection);
      }
    }

    TEST_METHOD(theAnisotropyIsTheMeanCosine) {
      for (const auto g : std::array{static_cast<Float>(-0.6), Zero<Float>(), static_cast<Float>(0.3), static_cast<Float>(0.8)}) {
        const auto lobe = HenyeyGreensteinLobe(direction(), g);
        Assert::AreEqual(g, meanSampledCosine(lobe, direction()), static_cast<Float>(5e-3), L"mean cosine", LINE_INFO());
      }
    }

    // the ends of the range: all the light goes on, or back
    TEST_METHOD(atFullAnisotropyTheLightKeepsItsLine) {
      for (const auto g : std::array{NegativeOne<Float>(), One<Float>()}) {
        const auto lobe = HenyeyGreensteinLobe(direction(), g);
        for (const auto xi : std::array{Zero<Float>(), static_cast<Float>(0.3), static_cast<Float>(0.999)}) {
          const auto sampled = lobe.sample(Float4(xi, static_cast<Float>(0.4), Zero<Float>(), Zero<Float>()));
          Assert::AreEqual(g, dot3(sampled, direction()), static_cast<Float>(1e-5), L"along the line", LINE_INFO());
        }
        const auto density = firstLane(lobe.density(Float3x8(convert<Float3>(direction() * Float4(g)))));
        Assert::AreEqual(Zero<Float>(), density, L"no value in the one direction, but a number", LINE_INFO());
      }
    }

    TEST_METHOD(withoutAnisotropyItScattersEvenly) {
      const auto lobe = HenyeyGreensteinLobe(direction(), Zero<Float>());
      const auto even = static_cast<Float>(1 / (4 * 3.14159265358979323846));
      for (const auto &towards : {direction(), -direction(), tangentFrame(direction()).row0}) {
        Assert::AreEqual(
            even, firstLane(lobe.evaluate(Float3x8(convert<Float3>(towards)))), static_cast<Float>(1e-6), L"value", LINE_INFO()
        );
      }
    }

    TEST_METHOD(directionsAreUnitVectors) {
      const auto lobe = HenyeyGreensteinLobe(direction(), static_cast<Float>(0.7));
      Float8 xiX, xiY;
      sequencePoints2D(sequenceOffset2D(9u), 0, xiX, xiY);
      alignas(YMM_ALIGNMENT) Float lengths[Float8::SIZE];
      store(length(lobe.sample(xiX, xiY).directions), lengths);
      for (const auto length : lengths) {
        Assert::AreEqual(One<Float>(), length, static_cast<Float>(1e-5), L"unit length", LINE_INFO());
      }
    }
  };
}
