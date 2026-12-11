#include "raytracing_tests.h"

#include <raytracing/common/float_array.h>
#include <raytracing/common/RefractionIndices.h>
#include <raytracing/shading/brdf/SpecularFresnel.h>

#include <cmath>
#include <limits>

namespace raytracer::test {
  TEST_CLASS(SpecularAlbedoTest) {
    // The directional albedo of the GGX lobe of F = 1 at the cosine, by midpoint quadrature over the hemisphere of
    // the BRDF D G2 / (4 NoV NoL) times NoL: independent of the tables' VNDF samples
    static double integratedAlbedo(const Float cosine, const Float roughness) {
      constexpr int Steps = 400;
      const auto V = Float4(std::sqrt(One<Float>() - cosine * cosine), Zero<Float>(), cosine, Zero<Float>());
      auto sum = 0.0;
      for (auto i = 0; i < Steps; ++i) {
        const auto theta = 0.5 * Pi<double>() * (i + 0.5) / Steps;
        for (auto j = 0; j < Steps; ++j) {
          const auto phi = 2.0 * Pi<double>() * (j + 0.5) / Steps;
          const auto L = Float4(static_cast<Float>(std::sin(theta) * std::cos(phi)),
                                static_cast<Float>(std::sin(theta) * std::sin(phi)),
                                static_cast<Float>(std::cos(theta)), Zero<Float>());
          const auto H = normalize3(V + L);
          const auto NoL = z(L);
          sum += static_cast<double>(brdf::evaluateGGX_DG(cosine, NoL, z(H), roughness) * NoL) * std::sin(theta);
        }
      }
      return sum * (0.5 * Pi<double>() / Steps) * (2.0 * Pi<double>() / Steps);
    }

  public:
    TEST_METHOD(mirrorAlbedoIsItsFresnelReflectance) {
      const auto& tables = brdf::SpecularAlbedo::tables();
      const auto glass = RefractionIndices::refractionEta(One<Float>(), OneHalf<Float>());
      for (const auto cosine : floatArray({0.984375, 0.703125, 0.296875, 0.046875})) {
        const auto schlick = tables.schlick(cosine, Zero<Float>());
        Assert::AreEqual(One<Float>(), x(schlick), static_cast<Float>(1e-3), L"E_1", LINE_INFO());
        Assert::AreEqual(
            std::pow(One<Float>() - cosine, static_cast<Float>(5)), y(schlick), static_cast<Float>(1e-3), L"E_5",
            LINE_INFO()
        );
        Assert::AreEqual(
            cosine * std::pow(One<Float>() - cosine, static_cast<Float>(6)), w(schlick), static_cast<Float>(1e-3),
            L"E_6", LINE_INFO()
        );
        const auto dielectric = tables.dielectric(cosine, Zero<Float>(), glass);
        const auto F = x(brdf::fresnelReflectance(Float4(cosine), glass));
        Assert::AreEqual(F, x(dielectric), static_cast<Float>(1e-3), L"E_R", LINE_INFO());
        Assert::AreEqual(One<Float>() - F, y(dielectric), static_cast<Float>(1e-3), L"E_T", LINE_INFO());
      }
    }

    TEST_METHOD(roughAlbedoIsTheIntegratedBRDF) {
      // single scattering loses energy, the more the rougher and the more grazing
      const auto& tables = brdf::SpecularAlbedo::tables();
      for (const auto roughness : floatArray({0.258064, 0.516129, 1.0})) {
        for (const auto cosine : floatArray({0.890625, 0.484375, 0.140625})) {
          const auto reference = static_cast<Float>(integratedAlbedo(cosine, roughness));
          Assert::AreEqual(
              reference, x(tables.schlick(cosine, roughness)), static_cast<Float>(0.01), L"E_1", LINE_INFO()
          );
          Assert::IsTrue(reference < static_cast<Float>(0.995), L"loses energy", LINE_INFO());
        }
      }
    }

    TEST_METHOD(averageAlbedoIsTheCosineWeightedMean) {
      // a mirror's Schlick term: 2 integral of (1 - mu)^5 mu dmu = 1 / 21
      const auto& tables = brdf::SpecularAlbedo::tables();
      Assert::AreEqual(
          One<Float>(), x(tables.averageSchlick(Zero<Float>())), static_cast<Float>(1e-3), L"E_1 avg", LINE_INFO()
      );
      Assert::AreEqual(
          static_cast<Float>(1.0 / 21.0), y(tables.averageSchlick(Zero<Float>())), static_cast<Float>(2e-3), L"E_5 avg",
          LINE_INFO()
      );
      // and its edge term's: 2 integral of mu (1 - mu)^6 mu dmu = 1 / 126, nothing lost between its microfacets
      Assert::AreEqual(
          static_cast<Float>(1.0 / 126.0), w(tables.averageSchlick(Zero<Float>())), static_cast<Float>(1e-3),
          L"E_6 avg", LINE_INFO()
      );
      Assert::AreEqual(
          Zero<Float>(), tables.averageEdge(Zero<Float>()), static_cast<Float>(1e-6), L"lost", LINE_INFO()
      );
      Assert::IsTrue(tables.averageEdge(One<Float>()) > Zero<Float>(), L"lost when rough", LINE_INFO());
      Assert::IsTrue(
          x(tables.averageSchlick(One<Float>())) < x(tables.averageSchlick(Half<Float>())), L"rougher, darker",
          LINE_INFO()
      );
    }

    TEST_METHOD(dielectricLobesKeepAtMostTheLight) {
      // from either side of glass; leaving it, total reflection keeps the light in the reflected lobe
      const auto& tables = brdf::SpecularAlbedo::tables();
      const auto entering = RefractionIndices::refractionEta(One<Float>(), OneHalf<Float>());
      const auto leavingGlass = RefractionIndices::refractionEta(OneHalf<Float>(), One<Float>());
      for (const auto eta : {entering, leavingGlass}) {
        for (const auto roughness : floatArray({0.0, 0.3, 0.8})) {
          for (const auto cosine : floatArray({0.9, 0.5, 0.1})) {
            const auto albedo = tables.dielectric(cosine, roughness, eta);
            Assert::IsTrue(x(albedo) + y(albedo) < static_cast<Float>(1.005), L"at most the light", LINE_INFO());
            Assert::IsTrue(x(albedo) + y(albedo) > Half<Float>(), L"most of it", LINE_INFO());
          }
        }
      }
      const auto leaving = tables.dielectric(
          static_cast<Float>(0.3), Zero<Float>(),
          RefractionIndices::refractionEta(OneHalf<Float>(), One<Float>())
      );
      Assert::AreEqual(One<Float>(), x(leaving), static_cast<Float>(1e-3), L"total reflection", LINE_INFO());
    }

    TEST_METHOD(compensatedWhiteLobesReflectAllTheLight) {
      // Turquin 2019: a conductor of F = 1 and both lobes of a dielectric interface keep all the light at every angle
      // and roughness, and on average
      const auto white =
          brdf::SpecularFresnel::opaque(One<spectral::SpectralVector>(), One<spectral::SpectralVector>());
      const auto glass = brdf::SpecularFresnel::dielectricInterface(
          One<spectral::SpectralVector>(),
          RefractionIndices::refractionEta(One<Float>(), OneHalf<Float>())
      );
      const auto& tables = brdf::SpecularAlbedo::tables();
      for (const auto roughness : floatArray({0.2, 0.6, 1.0})) {
        for (const auto cosine : floatArray({0.9, 0.5, 0.1})) {
          Assert::AreEqual(
              One<Float>(), x1(white.directionalAlbedo(cosine, roughness)), static_cast<Float>(1e-5), L"conductor",
              LINE_INFO()
          );
          const auto lobes = tables.dielectric(
              cosine, roughness, RefractionIndices::refractionEta(One<Float>(), OneHalf<Float>())
          );
          Assert::AreEqual(
              One<Float>(), (x(lobes) + y(lobes)) * x1(glass.multipleScattering(cosine, roughness)),
              static_cast<Float>(1e-5), L"dielectric", LINE_INFO()
          );
        }
        Assert::AreEqual(
            One<Float>(), x1(white.averageAlbedo(roughness)), static_cast<Float>(2e-3), L"conductor's mean", LINE_INFO()
        );
        const auto averages = tables.averageDielectric(
            roughness, RefractionIndices::refractionEta(One<Float>(), OneHalf<Float>())
        );
        Assert::AreEqual(
            One<Float>(), x(averages) + y(averages), static_cast<Float>(1e-5), L"dielectric's mean", LINE_INFO()
        );
      }
    }

    TEST_METHOD(schlicksLobeAtEightCosinesIsTheSameAsOneByOne) {
      const auto& tables = brdf::SpecularAlbedo::tables();
      // within the table, at its ends and beyond them; the last lane holds no number, and takes the first column
      const auto cosines = Float8(
          static_cast<Float>(0.4), Zero<Float>(), One<Float>(), static_cast<Float>(0.015625),
          static_cast<Float>(0.984375), static_cast<Float>(-0.5), Two<Float>(),
          std::numeric_limits<Float>::quiet_NaN()
      );
      for (const auto roughness : floatArray({0, 0.3, 0.73, 1})) {
        Float8 E1, E5;
        tables.schlick(cosines, roughness, E1, E5);
        const auto E6 = tables.schlickEdge(cosines, roughness);
        for (auto lane = Zero<ASizeT>(); lane < Float8::SIZE; ++lane) {
          const auto cosine = lane + One<ASizeT>() < Float8::SIZE ? cosines[lane] : Zero<Float>();
          const auto expected = tables.schlick(cosine, roughness);
          Assert::AreEqual(x(expected), E1[lane], L"E_1", LINE_INFO());
          Assert::AreEqual(y(expected), E5[lane], L"E_5", LINE_INFO());
          Assert::AreEqual(w(expected), E6[lane], L"E_6", LINE_INFO());
        }
      }
    }

    TEST_METHOD(dielectricLobesAtEightCosinesAreTheSameAsOneByOne) {
      const auto& tables = brdf::SpecularAlbedo::tables();
      const auto cosines = Float8(
          static_cast<Float>(0.4), Zero<Float>(), One<Float>(), static_cast<Float>(0.015625),
          static_cast<Float>(0.984375), static_cast<Float>(-0.5), Two<Float>(),
          std::numeric_limits<Float>::quiet_NaN()
      );
      // from either side of the interface
      for (const auto& eta : {
               RefractionIndices::refractionEta(One<Float>(), OneHalf<Float>()),
               RefractionIndices::refractionEta(OneHalf<Float>(), One<Float>()),
           }) {
        for (const auto roughness : floatArray({0, 0.3, 0.73, 1})) {
          Float8 ER, ET;
          tables.dielectric(cosines, roughness, eta, ER, ET);
          for (auto lane = Zero<ASizeT>(); lane < Float8::SIZE; ++lane) {
            // the last lane holds no number, and takes the first column
            const auto cosine = lane + One<ASizeT>() < Float8::SIZE ? cosines[lane] : Zero<Float>();
            const auto expected = tables.dielectric(cosine, roughness, eta);
            Assert::AreEqual(x(expected), ER[lane], L"E_R", LINE_INFO());
            Assert::AreEqual(y(expected), ET[lane], L"E_T", LINE_INFO());
          }
        }
      }
    }

    TEST_METHOD(lobeAlbedoOfEightCosinesIsTheSameAsOneByOne) {
      const auto cosines = Float8(
          static_cast<Float>(0.4), Zero<Float>(), One<Float>(), static_cast<Float>(0.1), static_cast<Float>(0.9),
          static_cast<Float>(0.25), static_cast<Float>(0.6), static_cast<Float>(0.75)
      );
      const auto glass = RefractionIndices::refractionEta(One<Float>(), OneHalf<Float>());
      const brdf::SpecularFresnel lobes[] = {
          brdf::SpecularFresnel::opaque(
              spectral::SpectralVector(Half<Float>()), spectral::SpectralVector(static_cast<Float>(0.04))
          ),
          brdf::SpecularFresnel::dielectricInterface(One<spectral::SpectralVector>(), glass),
      };
      for (const auto& lobe : lobes) {
        for (const auto roughness : floatArray({0, 0.3, 0.73, 1})) {
          const auto terms = lobe.albedoTerms(cosines, roughness);
          for (auto lane = Zero<ASizeT>(); lane < Float8::SIZE; ++lane) {
            const auto expected = lobe.directionalAlbedo(cosines[lane], roughness);
            const auto actual = lobe.directionalAlbedoOf(terms, lane);
            for (auto wavelength = Zero<ASizeT>(); wavelength < Float8::SIZE; ++wavelength) {
              Assert::AreEqual(expected[wavelength], actual[wavelength], L"the lane's albedo", LINE_INFO());
            }
          }
        }
      }
    }

    TEST_METHOD(lobeAlbedoIsTheWeightTimesItsFresnelsAlbedo) {
      const auto& tables = brdf::SpecularAlbedo::tables();
      const auto lobe = brdf::SpecularFresnel::opaque(
          spectral::SpectralVector(Half<Float>()), spectral::SpectralVector(static_cast<Float>(0.04))
      );
      const auto schlick = tables.schlick(static_cast<Float>(0.4), static_cast<Float>(0.3));
      const auto compensation = One<Float>() + static_cast<Float>(0.04) * (One<Float>() - x(schlick)) / x(schlick);
      Assert::AreEqual(
          Half<Float>() * (static_cast<Float>(0.04) * x(schlick) + static_cast<Float>(0.96) * y(schlick))
              * compensation,
          x1(lobe.directionalAlbedo(static_cast<Float>(0.4), static_cast<Float>(0.3))), static_cast<Float>(1e-6),
          L"F0 E_1 + (1 - F0) E_5, compensated", LINE_INFO()
      );
      Assert::AreEqual(
          compensation, x1(lobe.multipleScattering(static_cast<Float>(0.4), static_cast<Float>(0.3))),
          static_cast<Float>(1e-6), L"1 + F0 (1 - E_1) / E_1", LINE_INFO()
      );
      const auto glass = RefractionIndices::refractionEta(One<Float>(), OneHalf<Float>());
      const auto dielectric = brdf::SpecularFresnel::dielectricInterface(One<spectral::SpectralVector>(), glass);
      Assert::AreEqual(
          x(tables.averageDielectric(static_cast<Float>(0.3), glass)),
          x8(dielectric.averageAlbedo(static_cast<Float>(0.3))), static_cast<Float>(1e-6), L"E_R avg", LINE_INFO()
      );
      Assert::AreEqual(
          Zero<Float>(),
          x1(brdf::SpecularFresnel().directionalAlbedo(static_cast<Float>(0.4), static_cast<Float>(0.3))), L"no lobe",
          LINE_INFO()
      );
    }
  };
}
