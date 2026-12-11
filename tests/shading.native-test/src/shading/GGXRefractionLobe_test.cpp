#include "lobe_checks.h"

#include <array>
#include <cmath>

namespace shading::test {
  TEST_CLASS(GGXRefractionLobeTest) {
    [[nodiscard]] static Float4 normal() {
      return normalize3(Float4(static_cast<Float>(0.3), One<Float>(), static_cast<Float>(-0.2), Zero<Float>()));
    }

    [[nodiscard]] static Float4 view() {
      return normalize3(Float4(static_cast<Float>(0.5), One<Float>(), static_cast<Float>(0.3), Zero<Float>()));
    }

    // 8 ratios of the indices out of dense flint glass (a dispersive interface's wavelengths, the shortest first):
    // the view lies near their critical angles, so some microfacets refract some of them and reflect the others
    // totally
    [[nodiscard]] static Float8 flintRatios() {
      return Float8(
          Float4(static_cast<Float>(1.86), static_cast<Float>(1.83), static_cast<Float>(1.81), static_cast<Float>(1.8)),
          Float4(
              static_cast<Float>(1.79), static_cast<Float>(1.785), static_cast<Float>(1.78), static_cast<Float>(1.775)
          )
      );
    }

    // 8 points of the unit square, a lane each
    static void points(Float8 &xiX, Float8 &xiY) {
      const auto lanes = Float8(
          Float4(Zero<Float>(), One<Float>(), Two<Float>(), static_cast<Float>(3)),
          Float4(static_cast<Float>(4), static_cast<Float>(5), static_cast<Float>(6), static_cast<Float>(7))
      );
      xiX = (lanes + Half<Float8>()) * Float8(static_cast<Float>(0.125));
      const auto spread = lanes * Float8(static_cast<Float>(0.381966)) + Float8(static_cast<Float>(0.1));
      xiY = spread - floor(spread);
    }

    // refracted to below the surface (a total reflection's direction is the zero vector)
    [[nodiscard]] static bool belowTheSurface(const Float4 &direction, const Float density) {
      return density > Zero<Float>() && dot3(direction, normal()) < static_cast<Float>(-0.05);
    }

  public:
    TEST_METHOD(samplesMatchTheValueAndTheDensity) {
      // into glass and out of it
      for (const auto eta : std::array{static_cast<Float>(1 / 1.5), static_cast<Float>(1.5)}) {
        for (const auto alpha : std::array{static_cast<Float>(0.1), static_cast<Float>(0.4)}) {
          const auto lobe = GGXRefractionLobe(normal(), view(), alpha, eta);
          assertSamplesMatchTheLobe(lobe, static_cast<Float>(5e-3), L"GGX refraction", belowTheSurface);
        }
      }
    }

    TEST_METHOD(intoTheDenserMediumEveryMicrofacetRefracts) {
      const auto lobe = GGXRefractionLobe(normal(), view(), static_cast<Float>(0.3), static_cast<Float>(1 / 1.5));
      Assert::AreEqual(
          One<Float>(), densityIntegral(lobe, normal()), static_cast<Float>(0.03), L"integral", LINE_INFO()
      );
    }

    TEST_METHOD(outOfTheDenserMediumSomeReflectTotally) {
      // a view at 37 degrees inside glass, whose critical angle is 42 degrees: the rough surface's microfacets
      // reflect a part of it totally
      const auto V = normalize3(normal() + tangentFrame(normal()).row0 * static_cast<Float>(0.75));
      const auto lobe = GGXRefractionLobe(normal(), V, static_cast<Float>(0.3), static_cast<Float>(1.5));
      const auto integral = densityIntegral(lobe, normal());
      Assert::IsTrue(integral > static_cast<Float>(0.2), L"some refract", LINE_INFO());
      Assert::IsTrue(integral < static_cast<Float>(0.9), L"some reflect totally", LINE_INFO());
    }

    TEST_METHOD(samplesOfRatiosAreEachRatiosOwnSamples) {
      // a ratio per lane: each lane's sample is the sample of the lobe of its ratio at the same point
      Float8 xiX, xiY;
      points(xiX, xiY);
      const auto alpha = static_cast<Float>(0.3);
      const auto etas = flintRatios();
      const auto samples = GGXRefractionLobe(normal(), view(), alpha, One<Float>()).sample(xiX, xiY, etas);
      for (auto lane = Zero<ASizeT>(); lane < Float8::SIZE; ++lane) {
        const auto own = GGXRefractionLobe(normal(), view(), alpha, etas[lane]).sample(xiX, xiY);
        const auto direction = convert<Float4>(aos(samples.directions, lane));
        const auto ownDirection = convert<Float4>(aos(own.directions, lane));
        Assert::IsTrue(allTrue3(direction == ownDirection), L"direction", LINE_INFO());
        Assert::AreEqual(own.weights[lane], samples.weights[lane], L"weight", LINE_INFO());
        Assert::AreEqual(own.densities[lane], samples.densities[lane], L"density", LINE_INFO());
        Assert::AreEqual(own.fresnelCosines[lane], samples.fresnelCosines[lane], L"Fresnel cosine", LINE_INFO());
      }
    }

    TEST_METHOD(densitiesOfADirectionAreEachRatiosOwnDensities) {
      // the directions that the ratios' samples refract into: at each, every ratio's density and Fresnel cosine are
      // those of the lobe of that ratio, its own ratio's the sample's density
      Float8 xiX, xiY;
      points(xiX, xiY);
      const auto alpha = static_cast<Float>(0.3);
      const auto etas = flintRatios();
      const auto lobe = GGXRefractionLobe(normal(), view(), alpha, One<Float>());
      const auto samples = lobe.sample(xiX, xiY, etas);
      auto refracting = Zero<ASizeT>();
      for (auto sample = Zero<ASizeT>(); sample < Float8::SIZE; ++sample) {
        const auto direction = convert<Float4>(aos(samples.directions, sample));
        if (!belowTheSurface(direction, samples.densities[sample])) {
          continue;
        }
        ++refracting;
        Float8 fresnelCosines;
        const auto densities = lobe.densities(direction, etas, fresnelCosines);
        Assert::AreEqual(samples.densities[sample], densities[sample], static_cast<Float>(1e-6) * densities[sample],
                         L"the sample's own", LINE_INFO());
        for (auto lane = Zero<ASizeT>(); lane < Float8::SIZE; ++lane) {
          const auto own = GGXRefractionLobe(normal(), view(), alpha, etas[lane]);
          const auto directions = Float3x8(convert<Float3>(direction));
          Assert::AreEqual(firstLane(own.density(directions)), densities[lane], L"density", LINE_INFO());
          Assert::AreEqual(firstLane(own.fresnelCosines(directions)), fresnelCosines[lane], static_cast<Float>(1e-6),
                           L"Fresnel cosine", LINE_INFO());
        }
      }
      Assert::IsTrue(refracting >= 4, L"most samples refract", LINE_INFO());
    }

    TEST_METHOD(aRatioThatDoesNotRefractIntoADirectionHasNoDensityThere) {
      // out of the glass, a ratio eta refracts into a direction only where L . V < -1 / eta (its microfacet faces V
      // and L lies behind it): at -0.55 the ratios 1.86 and 1.83 do, the others don't
      const auto V = view();
      const auto across = normalize3(-normal() + V * dot3v(normal(), V));
      const auto direction = V * Float4(static_cast<Float>(-0.55))
          + across * Float4(std::sqrt(static_cast<Float>(1 - 0.55 * 0.55)));
      const auto lobe = GGXRefractionLobe(normal(), V, static_cast<Float>(0.3), One<Float>());
      Float8 fresnelCosines;
      const auto densities = lobe.densities(direction, flintRatios(), fresnelCosines);
      for (auto lane = Zero<ASizeT>(); lane < Float8::SIZE; ++lane) {
        Assert::AreEqual(lane < 2, densities[lane] > Zero<Float>(), L"reaches it", LINE_INFO());
      }
    }

    TEST_METHOD(nothingRefractsToTheViewersSide) {
      const auto lobe = GGXRefractionLobe(normal(), view(), static_cast<Float>(0.4), static_cast<Float>(1 / 1.5));
      const auto direction = Float3x8(convert<Float3>(normal()));
      Assert::AreEqual(Zero<Float>(), firstLane(lobe.evaluate(direction)), L"value", LINE_INFO());
      Assert::AreEqual(Zero<Float>(), firstLane(lobe.density(direction)), L"density", LINE_INFO());
    }
  };
}
