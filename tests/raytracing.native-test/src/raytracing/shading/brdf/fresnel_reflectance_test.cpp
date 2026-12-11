#include "raytracing_tests.h"

#include <raytracing/common/float_array.h>

#include <cmath>
#include <utility>

namespace raytracer::test {
  // brdf::fresnelReflectance without total internal reflection (the exact Fresnel equations) for a ray from a medium
  // of index etaI towards one of index etaT
  static Float fresnelFrom(const Float negNdotI, const Float etaI, const Float etaT) {
    const auto eta = RefractionIndices::refractionEta(etaI, etaT);
    return x(brdf::fresnelReflectance(false, Float4(negNdotI), eta));
  }

  static Float fresnelDenseToLessDense(const Float negNdotI, const Float etaA, const Float etaB) {
    Assert::IsTrue(etaB < etaA, L"towards the less dense medium", LINE_INFO());
    return fresnelFrom(negNdotI, etaA, etaB);
  }

  static Float fresnelLessDenseToDense(const Float negNdotI, const Float etaA, const Float etaB) {
    Assert::IsTrue(etaB >= etaA, L"towards the denser medium", LINE_INFO());
    return fresnelFrom(negNdotI, etaA, etaB);
  }

  // The unpolarized Fresnel reflectance from the equations, in double precision: the mean of Rs and Rp for a ray from
  // the index n1 towards n2 at the cosine, 1 beyond the critical angle
  static double fresnelEquations(const double cosI, const double n1, const double n2) {
    const auto sinSqrT = (n1 / n2) * (n1 / n2) * (1.0 - cosI * cosI);
    if (sinSqrT > 1.0) {
      return 1.0;
    }
    const auto cosT = std::sqrt(1.0 - sinSqrT);
    const auto rs = (n1 * cosI - n2 * cosT) / (n1 * cosI + n2 * cosT);
    const auto rp = (n1 * cosT - n2 * cosI) / (n1 * cosT + n2 * cosI);
    return 0.5 * (rs * rs + rp * rp);
  }

  // The two lobes of a rough dielectric interface (Walter et al. 2007) for a ray along the incident direction onto the
  // normal (on the incident side), as Raytracer::traceGlossyReflection and traceRoughTransmission estimate them from
  // VNDF-sampled microfacet normals: each microfacet reflects its Fresnel reflectance and refracts the rest, weighed
  // by Smith's masking of the outgoing direction; directions on the wrong side and total reflections refract nothing
  struct Lobes {
    double reflected;
    double refracted;
  };

  static Lobes roughDielectricLobes(const Float4 &incident, const Float4 &normal, const Float4 &eta, const Float alpha) {
    constexpr ASizeT Samples = 1 << 14;
    const auto V = -incident;
    auto lobes = Lobes{0.0, 0.0};
    for (ASizeT i = 0; i < Samples; ++i) {
      const auto m = brdf::sampleGGXNormal(normal, V, sequencePoint2D(3u, i), alpha);
      const auto F = static_cast<double>(x(brdf::fresnelReflectance(incident, m, eta)));
      const auto reflected = reflect(incident, m);
      const auto NoR = dot3(normal, reflected);
      if (NoR > Zero<Float>()) {
        lobes.reflected += F * brdf::smithG1(NoR, alpha);
      }
      const auto refracted = refractEta(incident, m, dotv(m, incident), xxxx(eta));
      const auto NoT = -dot3(normal, refracted);
      if (!allTrue3(!refracted) && NoT > Zero<Float>()) {
        lobes.refracted += (1.0 - F) * brdf::smithG1(NoT, alpha);
      }
    }
    lobes.reflected /= Samples;
    lobes.refracted /= Samples;
    return lobes;
  }

  TEST_CLASS(FresnelReflectanceTest) {
  public:
    TEST_METHOD(atANormalItIsTheReflectanceOfTheCosine) {
      // entering glass and leaving it at 30 degrees
      const Float4 normal{OneY<Float4>()};
      const auto incident = normalize3(Float4{Half<Float>(), static_cast<Float>(-0.866), Zero<Float>(), Zero<Float>()});
      const auto entering = RefractionIndices::refractionEta(One<Float>(), OneHalf<Float>());
      const auto leaving = RefractionIndices::refractionEta(OneHalf<Float>(), One<Float>());
      Assert::AreEqual(
          x(brdf::fresnelReflectance(false, Float4(static_cast<Float>(0.866)), entering)),
          x(brdf::fresnelReflectance(incident, normal, entering)), static_cast<Float>(1e-4), L"entering", LINE_INFO()
      );
      Assert::AreEqual(
          x(brdf::fresnelReflectance(false, Float4(static_cast<Float>(0.866)), leaving)),
          x(brdf::fresnelReflectance(incident, normal, leaving)), static_cast<Float>(1e-4), L"leaving", LINE_INFO()
      );
    }

    TEST_METHOD(atANormalItReflectsTotallyBeyondTheCriticalAngle) {
      // leaving glass at 60 degrees, beyond the critical angle of 41.8 degrees
      const Float4 normal{OneY<Float4>()};
      const auto incident = normalize3(Float4{static_cast<Float>(0.866), -Half<Float>(), Zero<Float>(), Zero<Float>()});
      const auto leaving = RefractionIndices::refractionEta(OneHalf<Float>(), One<Float>());
      Assert::AreEqual(One<Float>(), x(brdf::fresnelReflectance(incident, normal, leaving)), L"total", LINE_INFO());
    }

    TEST_METHOD(roughDielectricLobesKeepTheEnergy) {
      // the lobes add up to about 1 (the single-scattering microfacet model loses a few percent to masking), and a
      // smooth surface's split: the reflected lobe near its Fresnel reflectance
      const Float4 normal{OneY<Float4>()};
      const auto incident =
          normalize3(Float4{static_cast<Float>(0.707), static_cast<Float>(-0.707), Zero<Float>(), Zero<Float>()});
      const auto entering = RefractionIndices::refractionEta(One<Float>(), OneHalf<Float>());
      for (const auto alpha : floatArray({0.05, 0.3})) {
        const auto lobes = roughDielectricLobes(incident, normal, entering, alpha);
        Assert::IsTrue(lobes.reflected + lobes.refracted <= 1.0 + 1e-3, L"no light gained", LINE_INFO());
        Assert::IsTrue(
            lobes.reflected + lobes.refracted > (alpha < static_cast<Float>(0.1) ? 0.98 : 0.9), L"little lost",
            LINE_INFO()
        );
      }
      const auto smooth = roughDielectricLobes(incident, normal, entering, static_cast<Float>(0.05));
      Assert::AreEqual(static_cast<double>(x(brdf::fresnelReflectance(incident, normal, entering))), smooth.reflected,
                       0.005, L"near the smooth surface's reflectance", LINE_INFO());
    }

    TEST_METHOD(totallyReflectingMicrofacetsReflectTheirLight) {
      // leaving glass at 40 degrees, just below the critical angle: the microfacets tilted beyond it reflect totally,
      // so the rough surface reflects more than the smooth one, and no light is lost to the total reflections
      const Float4 normal{OneY<Float4>()};
      const auto incident =
          normalize3(Float4{static_cast<Float>(0.643), static_cast<Float>(-0.766), Zero<Float>(), Zero<Float>()});
      const auto leaving = RefractionIndices::refractionEta(OneHalf<Float>(), One<Float>());
      const auto lobes = roughDielectricLobes(incident, normal, leaving, static_cast<Float>(0.2));
      Assert::IsTrue(lobes.reflected > x(brdf::fresnelReflectance(incident, normal, leaving)) + 0.05,
                     L"more reflection", LINE_INFO());
      Assert::IsTrue(lobes.reflected + lobes.refracted > 0.85, L"the total reflections stay", LINE_INFO());
    }

    TEST_METHOD(atNormalIncidenceItIsR0AirToGlass) {
      const auto etaAir = One<Float>();
      const auto etaGlass = OneHalf<Float>();
      const Float r = fresnelLessDenseToDense(One<Float>(), etaAir, etaGlass);
      const Float expectedR0 = ((etaAir - etaGlass) / (etaAir + etaGlass));
      const Float expectedR0Sq = expectedR0 * expectedR0;

      Assert::AreEqual(expectedR0Sq, r, static_cast<Float>(1e-6), L"normal incidence should equal R0", LINE_INFO());
    }

    TEST_METHOD(atAGrazingAngleItReflectsAll) {
      // negNdotI -> 0 means grazing
      const Float r = fresnelLessDenseToDense(Zero<Float>(), One<Float>(), OneHalf<Float>());

      Assert::AreEqual(One<Float>(), r, static_cast<Float>(1e-5), L"grazing angle should approach 1.0", LINE_INFO());
    }

    TEST_METHOD(itGrowsWithTheAngle) {
      // As negNdotI decreases (angle from normal grows), reflectance must grow
      const Float r0 = fresnelLessDenseToDense(One<Float>(), One<Float>(), OneHalf<Float>());
      const Float r1 = fresnelLessDenseToDense(static_cast<Float>(0.7), One<Float>(), OneHalf<Float>());
      const Float r2 = fresnelLessDenseToDense(static_cast<Float>(0.3), One<Float>(), OneHalf<Float>());
      const Float r3 = fresnelLessDenseToDense(static_cast<Float>(0.05), One<Float>(), OneHalf<Float>());

      Assert::IsTrue(r0 <= r1, L"r should grow as angle increases (0 -> 0.7)", LINE_INFO());
      Assert::IsTrue(r1 <= r2, L"r should grow as angle increases (0.7 -> 0.3)", LINE_INFO());
      Assert::IsTrue(r2 <= r3, L"r should grow as angle increases (0.3 -> 0.05)", LINE_INFO());
    }

    TEST_METHOD(reflectanceInUnitRange) {
      // 0 to 1 in steps of 0.1
      for (auto step = Zero<ASizeT>(); step <= 10; ++step) {
        const auto negNdotI = static_cast<Float>(step) * static_cast<Float>(0.1);
        const Float r = fresnelLessDenseToDense(negNdotI, One<Float>(), OneHalf<Float>());
        Assert::IsTrue(r >= Zero<Float>() && r <= One<Float>(), L"reflectance must be in [0,1]", LINE_INFO());
      }
    }

    TEST_METHOD(waterAirR0) {
      // Water R0 ~ ((1.333 - 1) / (1.333 + 1))^2 ~ 0.02037
      const Float r = fresnelLessDenseToDense(One<Float>(), One<Float>(), static_cast<Float>(1.333));
      Assert::AreEqual(static_cast<Float>(0.02037), r, static_cast<Float>(0.0001), L"water-air R0", LINE_INFO());
    }

    TEST_METHOD(glassAirR0) {
      // Glass R0 ~ ((1.0 - 1.5) / (1.0 + 1.5))^2 = 0.04
      const Float r = fresnelLessDenseToDense(One<Float>(), One<Float>(), OneHalf<Float>());
      Assert::AreEqual(static_cast<Float>(0.04), r, static_cast<Float>(1e-6), L"glass-air R0", LINE_INFO());
    }

    TEST_METHOD(enteringLessDenseAtNormalIncidenceIsR0) {
      // Going from glass (1.5) -> air (1.0): less dense path. Use the dense->less helper.
      // At normal incidence Snell yields cosPhi = sqrt(1 - eta^2 * (1 - negNdotI^2)).
      // For negNdotI = 1.0 (normal incidence): cosPhi = sqrt(1 - eta^2 + eta^2) = 1.
      const Float r = fresnelDenseToLessDense(One<Float>(), OneHalf<Float>(), One<Float>());
      const auto expectedR0Sq = static_cast<Float>(0.04);
      Assert::AreEqual(expectedR0Sq, r, static_cast<Float>(1e-6), L"glass->air at normal incidence", LINE_INFO());
    }

    TEST_METHOD(enteringLessDenseReflectsAsTheOppositeWayAtTheTransmittedAngle) {
      // Glass -> air at cos 0.9: Snell gives cos 0.75664 for the transmitted ray; the Fresnel equations are reciprocal
      const Float r = fresnelDenseToLessDense(static_cast<Float>(0.9), OneHalf<Float>(), One<Float>());
      Assert::AreEqual(
          fresnelLessDenseToDense(static_cast<Float>(0.756637), One<Float>(), OneHalf<Float>()), r,
          static_cast<Float>(1e-6), L"reciprocal", LINE_INFO()
      );
      Assert::AreEqual(
          static_cast<Float>(fresnelEquations(0.9, 1.5, 1.0)), r, static_cast<Float>(1e-6), L"glass->air at cos 0.9",
          LINE_INFO()
      );
    }

    TEST_METHOD(itIsTheMeanOfTheSAndPPolarizedReflectances) {
      for (const auto [n1, n2] :
           {std::pair{One<Float>(), OneHalf<Float>()}, std::pair{OneHalf<Float>(), One<Float>()},
            std::pair{One<Float>(), static_cast<Float>(2.42)}, std::pair{One<Float>(), static_cast<Float>(0.345)}}) {
        for (const auto cosine : floatArray({1.0, 0.95, 0.8, 0.6, 0.4, 0.2, 0.05})) {
          const auto expected = static_cast<Float>(fresnelEquations(cosine, n1, n2));
          const auto r = x(brdf::fresnelReflectance(Float4(cosine), RefractionIndices::refractionEta(n1, n2)));
          Assert::AreEqual(expected, r, static_cast<Float>(1e-5), L"Fresnel equations", LINE_INFO());
        }
      }
    }

    TEST_METHOD(equalIndicesReflectNothingAtAnyAngle) {
      // Schlick's approximation would rise to 1 at grazing angles even for R0 = 0
      for (const auto index : {One<Float>(), OneHalf<Float>()}) {
        const auto eta = RefractionIndices::refractionEta(index, index);
        for (const auto cosine : floatArray({1.0, 0.5, 0.1, 0.01, 0.0})) {
          Assert::AreEqual(
              Zero<Float>(), x(brdf::fresnelReflectance(Float4(cosine), eta)), static_cast<Float>(1e-6),
              L"no interface", LINE_INFO()
          );
        }
      }
    }

    TEST_METHOD(itIsTheSquaredIndexRatioAtNormalIncidence) {
      for (const auto [n1, n2] :
           {std::pair{One<Float>(), static_cast<Float>(1.333)}, std::pair{One<Float>(), static_cast<Float>(2.42)},
            std::pair{static_cast<Float>(2.42), One<Float>()}}) {
        const auto expected = sqr((n1 - n2) / (n1 + n2));
        const auto r = x(brdf::fresnelReflectance(One<Float4>(), RefractionIndices::refractionEta(n1, n2)));
        Assert::AreEqual(expected, r, static_cast<Float>(1e-6), L"((n1 - n2) / (n1 + n2))^2", LINE_INFO());
      }
    }

    TEST_METHOD(itReflectsAllBeyondTheCriticalAngle) {
      // glass -> air: the critical angle's cosine is sqrt(1 - 1 / 1.5^2) = 0.745; just inside it the reflectance
      // rises steeply towards 1: at 0.75 the refracted cosine is 0.125, Rs = 0.8^2 and Rp = 0.6^2, half of it
      const auto leaving = RefractionIndices::refractionEta(OneHalf<Float>(), One<Float>());
      for (const auto cosine : floatArray({0.74, 0.5, 0.1, 0.0})) {
        Assert::AreEqual(One<Float>(), x(brdf::fresnelReflectance(Float4(cosine), leaving)), L"total", LINE_INFO());
      }
      Assert::IsTrue(
          x(brdf::fresnelReflectance(Float4(static_cast<Float>(0.75)), leaving)) < One<Float>(), L"inside", LINE_INFO()
      );
      Assert::AreEqual(
          Half<Float>(), x(brdf::fresnelReflectance(Float4(static_cast<Float>(0.75)), leaving)),
          static_cast<Float>(1e-5), L"steep", LINE_INFO()
      );
    }

    TEST_METHOD(fillsAllLanes) {
      const auto r = brdf::fresnelReflectance(
          false, Half<Float4>(), RefractionIndices::refractionEta(One<Float>(), OneHalf<Float>())
      );
      Assert::AreEqual(x(r), y(r), L"lane y", LINE_INFO());
      Assert::AreEqual(x(r), z(r), L"lane z", LINE_INFO());
      Assert::AreEqual(x(r), w(r), L"lane w", LINE_INFO());
    }

    TEST_METHOD(fresnelReflectanceIsOneForTotalInternalReflection) {
      const auto r = brdf::fresnelReflectance(
          true, Float4(static_cast<Float>(0.05)),
          RefractionIndices::refractionEta(OneHalf<Float>(), One<Float>())
      );
      Assert::AreEqual(One<Float>(), x(r), L"glass->air beyond the critical angle reflects all", LINE_INFO());
      Assert::AreEqual(One<Float>(), w(r), L"in all lanes", LINE_INFO());
    }

    TEST_METHOD(fresnelReflectanceIgnoresTotalInternalReflectionTowardsDenserMedium) {
      // A ray into a denser medium is never totally reflected, so the flag doesn't apply
      const auto eta = RefractionIndices::refractionEta(One<Float>(), OneHalf<Float>());
      const auto r = brdf::fresnelReflectance(true, Float4(static_cast<Float>(0.3)), eta);
      Assert::AreEqual(
          fresnelFrom(static_cast<Float>(0.3), One<Float>(), OneHalf<Float>()), x(r), L"Fresnel", LINE_INFO()
      );
    }
  };

  // vectorization's refract and reflect with the eta layout fresnelReflectance takes
  TEST_CLASS(FresnelRefractionTest) {
  public:
    TEST_METHOD(refractAirToGlassDirection) {
      // 45 degree incidence in xy-plane, normal +y, going into glass
      const Float4 incident = normalize3(Float4{One<Float>(), NegativeOne<Float>(), Zero<Float>(), Zero<Float>()});
      const Float4 normal{OneY<Float4>()};
      const Float4 eta = Float4{static_cast<Float>(1.0 / 1.5), OneHalf<Float>(), One<Float>(), OneHalf<Float>()};
      // NdotI is negative since ray goes against normal
      const auto refracted = refract(incident, normal, eta);

      // Snell: sin(theta_t) = (eta_i/eta_t) * sin(theta_i) = (1/1.5) * sin(45)
      // Refracted x component should match (eta_i/eta_t) * incident.x
      const Float expectedX = (static_cast<Float>(1.0 / 1.5)) * x(incident);
      Assert::AreEqual(expectedX, x(refracted), static_cast<Float>(1e-5), L"refracted x via Snell", LINE_INFO());
      // y should be negative (continuing through surface) and unit length
      Assert::IsTrue(y(refracted) < Zero<Float>(), L"refracted ray should travel through surface", LINE_INFO());
      const Float lenSq = x(refracted) * x(refracted) + y(refracted) * y(refracted) + z(refracted) * z(refracted);
      Assert::AreEqual(
          One<Float>(), lenSq, static_cast<Float>(1e-5), L"refracted ray should be unit length", LINE_INFO()
      );
    }

    TEST_METHOD(refractTotalInternalReflectionReturnsZero) {
      // Glass to air at very shallow angle => TIR
      const Float4 incident = normalize3(Float4{One<Float>(), static_cast<Float>(-0.05), Zero<Float>(), Zero<Float>()});
      const Float4 normal{OneY<Float4>()};
      // Going from glass(1.5) to air(1.0): eta = (1.5/1.0, 1.0/1.5, 1.5, 1.0)
      const Float4 eta = Float4{OneHalf<Float>(), static_cast<Float>(1.0 / 1.5), OneHalf<Float>(), One<Float>()};
      const auto refracted = refract(incident, normal, eta);

      // refract chooses by sign of NdotI; ensure TIR yields zero direction
      Assert::AreEqual(Zero<Float>(), x(refracted), L"TIR x should be zero", LINE_INFO());
      Assert::AreEqual(Zero<Float>(), y(refracted), L"TIR y should be zero", LINE_INFO());
      Assert::AreEqual(Zero<Float>(), z(refracted), L"TIR z should be zero", LINE_INFO());
    }

    TEST_METHOD(refractAtNormalIncidencePassesThrough) {
      // Ray straight along -y, normal +y => no bending
      const Float4 incident{Zero<Float>(), NegativeOne<Float>(), Zero<Float>(), Zero<Float>()};
      const Float4 normal{OneY<Float4>()};
      const Float4 eta = Float4{static_cast<Float>(1.0 / 1.5), OneHalf<Float>(), One<Float>(), OneHalf<Float>()};
      const auto refracted = refract(incident, normal, eta);

      Assert::AreEqual(Zero<Float>(), x(refracted), static_cast<Float>(1e-6), L"normal incidence x", LINE_INFO());
      Assert::AreEqual(
          NegativeOne<Float>(), y(refracted), static_cast<Float>(1e-6), L"normal incidence y unchanged", LINE_INFO()
      );
      Assert::AreEqual(Zero<Float>(), z(refracted), static_cast<Float>(1e-6), L"normal incidence z", LINE_INFO());
    }

    TEST_METHOD(refractEqualEtaGivesIdentity) {
      // Same medium on both sides => no refraction
      const Float4 incident = normalize3(Float4{One<Float>(), NegativeOne<Float>(), Zero<Float>(), Zero<Float>()});
      const Float4 normal{OneY<Float4>()};
      const auto eta = One<Float4>();
      const auto refracted = refract(incident, normal, eta);

      Assert::AreEqual(x(incident), x(refracted), static_cast<Float>(1e-5), L"same eta x preserved", LINE_INFO());
      Assert::AreEqual(y(incident), y(refracted), static_cast<Float>(1e-5), L"same eta y preserved", LINE_INFO());
    }

    TEST_METHOD(reflectFromHorizontalSurface) {
      // Ray going +x, -y bounces off ground (+y normal) => +x, +y
      const Float4 incident = normalize3(Float4{One<Float>(), NegativeOne<Float>(), Zero<Float>(), Zero<Float>()});
      const Float4 normal{OneY<Float4>()};
      const auto reflected = reflect(incident, normal);

      Assert::AreEqual(x(incident), x(reflected), static_cast<Float>(1e-6), L"reflected x preserved", LINE_INFO());
      Assert::AreEqual(-y(incident), y(reflected), static_cast<Float>(1e-6), L"reflected y flipped", LINE_INFO());
    }

    TEST_METHOD(reflectAtNormalIncidence) {
      // Ray straight into wall comes straight back
      const Float4 incident{Zero<Float>(), NegativeOne<Float>(), Zero<Float>(), Zero<Float>()};
      const Float4 normal{OneY<Float4>()};
      const auto reflected = reflect(incident, normal);

      Assert::AreEqual(Zero<Float>(), x(reflected), static_cast<Float>(1e-6), L"x stays zero", LINE_INFO());
      Assert::AreEqual(One<Float>(), y(reflected), static_cast<Float>(1e-6), L"y fully reversed", LINE_INFO());
    }

    TEST_METHOD(eightCosinesReflectAsEachAlone) {
      const auto cosines = Float8(
          Zero<Float>(), static_cast<Float>(0.05), static_cast<Float>(0.2), static_cast<Float>(0.4),
          static_cast<Float>(0.6), static_cast<Float>(0.75), static_cast<Float>(0.9), One<Float>()
      );
      alignas(YMM_ALIGNMENT) Float lanes[8];
      store(cosines, lanes);
      for (const auto &eta :
           {RefractionIndices::refractionEta(One<Float>(), OneHalf<Float>()),
            RefractionIndices::refractionEta(OneHalf<Float>(), One<Float>()),
            RefractionIndices::refractionEta(static_cast<Float>(1.33), static_cast<Float>(1.33))}) {
        alignas(YMM_ALIGNMENT) Float reflectances[8];
        store(brdf::fresnelReflectance(cosines, eta), reflectances);
        for (auto lane = 0; lane < 8; ++lane) {
          Assert::AreEqual(
              x(brdf::fresnelReflectance(Float4(lanes[lane]), eta)), reflectances[lane], static_cast<Float>(1e-7),
              L"lane", LINE_INFO()
          );
        }
      }
    }

    TEST_METHOD(eightIndicesReflectAsEachAlone) {
      // a dispersive interface: each lane its own indices, from glass into air beyond the critical angle of some
      const auto cosine = static_cast<Float>(0.72);
      const auto indices = floatArray({1.40, 1.42, 1.44, 1.46, 1.48, 1.50, 1.52, 1.54});
      for (const auto leaving : {false, true}) {
        alignas(YMM_ALIGNMENT) Float itoT[8];
        alignas(YMM_ALIGNMENT) Float ttoI[8];
        for (auto lane = 0; lane < 8; ++lane) {
          const auto eta = leaving ? RefractionIndices::refractionEta(indices[lane], One<Float>())
                                   : RefractionIndices::refractionEta(One<Float>(), indices[lane]);
          itoT[lane] = x(eta);
          ttoI[lane] = y(eta);
        }
        alignas(YMM_ALIGNMENT) Float reflectances[8];
        store(brdf::fresnelReflectance(Float8(cosine), Float8(itoT), Float8(ttoI)), reflectances);
        auto totallyReflecting = 0;
        for (auto lane = 0; lane < 8; ++lane) {
          const auto eta = leaving ? RefractionIndices::refractionEta(indices[lane], One<Float>())
                                   : RefractionIndices::refractionEta(One<Float>(), indices[lane]);
          const auto alone = x(brdf::fresnelReflectance(Float4(cosine), eta));
          Assert::AreEqual(alone, reflectances[lane], static_cast<Float>(1e-7), L"lane", LINE_INFO());
          totallyReflecting += reflectances[lane] == One<Float>() ? 1 : 0;
        }
        // sin^2 = 1 - 0.72^2 = 0.4816: n > 1.441 reflects totally into air
        Assert::AreEqual(leaving ? 5 : 0, totallyReflecting, L"total reflection per lane", LINE_INFO());
      }
    }
  };
}
