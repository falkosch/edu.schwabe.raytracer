#include "raytracing_tests.h"

#include <raytracing/common/float_array.h>
#include <raytracing/common/RefractionIndices.h>
#include <raytracing/shading/brdf/SpecularFresnel.h>

#include <cmath>

namespace raytracer::test {
  TEST_CLASS(SpecularFresnelTest) {
    static spectral::SpectralVector constant(const Float value) {
      return spectral::SpectralVector(value);
    }

  public:
    TEST_METHOD(opaqueLobeIsTheWeightTimesSchlicksApproximationOfF0) {
      const auto lobe = brdf::SpecularFresnel::opaque(constant(Half<Float>()), constant(static_cast<Float>(0.04)));
      const auto expected = Half<Float>()
                            * (static_cast<Float>(0.04)
                               + static_cast<Float>(0.96) * std::pow(static_cast<Float>(0.4), static_cast<Float>(5)));
      Assert::AreEqual(
          expected, x1(lobe.reflectance(Float4(static_cast<Float>(0.6)))), static_cast<Float>(1e-6), L"lane 0",
          LINE_INFO()
      );
      Assert::AreEqual(
          expected, x8(lobe.reflectance(Float4(static_cast<Float>(0.6)))), static_cast<Float>(1e-6), L"lane 7",
          LINE_INFO()
      );
    }

    TEST_METHOD(dielectricLobeIsTheWeightTimesTheIndicesFresnelReflectance) {
      const auto eta = RefractionIndices::refractionEta(RefractionIndices::Vacuum, RefractionIndices::Glass);
      const auto lobe = brdf::SpecularFresnel::dielectricInterface(constant(Half<Float>()), eta);
      for (const auto cosine : floatArray({1.0, 0.7, 0.2})) {
        const auto expected = Half<Float>() * x(brdf::fresnelReflectance(false, Float4(cosine), eta));
        Assert::AreEqual(
            expected, x1(lobe.reflectance(Float4(cosine))), static_cast<Float>(1e-6), L"cosine", LINE_INFO()
        );
      }
    }

    TEST_METHOD(dielectricLobeReflectsItsWeightBeyondTheCriticalAngle) {
      // leaving glass at 60 degrees, beyond the critical angle of 41.8 degrees; at 30 degrees it transmits
      const auto eta = RefractionIndices::refractionEta(RefractionIndices::Glass, RefractionIndices::Vacuum);
      const auto lobe = brdf::SpecularFresnel::dielectricInterface(constant(static_cast<Float>(0.8)), eta);
      Assert::AreEqual(
          static_cast<Float>(0.8), x1(lobe.reflectance(Half<Float4>())), static_cast<Float>(1e-6), L"total reflection",
          LINE_INFO()
      );
      Assert::IsTrue(
          x1(lobe.reflectance(Float4(static_cast<Float>(0.866)))) < static_cast<Float>(0.1), L"transmits", LINE_INFO()
      );
    }

    TEST_METHOD(weightIsClampedToOne) {
      // a weight above 1 (an unclamped spectrum's) reflects no more than all
      const auto lobe = brdf::SpecularFresnel::opaque(constant(static_cast<Float>(1.06)), constant(One<Float>()));
      Assert::AreEqual(
          One<Float>(), x1(lobe.reflectance(Half<Float4>())), static_cast<Float>(1e-6), L"at most 1", LINE_INFO()
      );
    }

    TEST_METHOD(f0IsClampedToOne) {
      // an F0 above 1 (a measured table in percent) reflects no more than all, at any angle and with its albedo
      const auto lobe = brdf::SpecularFresnel::opaque(One<spectral::SpectralVector>(), constant(static_cast<Float>(45)));
      for (const auto cosine : floatArray({1.0, 0.5, 0.05})) {
        Assert::AreEqual(
            One<Float>(), x1(lobe.reflectance(Float4(cosine))), static_cast<Float>(1e-6), L"at most 1", LINE_INFO()
        );
      }
      Assert::IsTrue(
          x1(lobe.averageAlbedo(Half<Float>())) <= One<Float>() + static_cast<Float>(1e-3), L"its albedo", LINE_INFO()
      );
      // and one below 0 is no lobe
      Assert::IsFalse(
          brdf::SpecularFresnel::opaque(One<spectral::SpectralVector>(), constant(NegativeOne<Float>())).reflects(),
          L"no lobe", LINE_INFO()
      );
    }

    TEST_METHOD(weightAndF0ArePerWavelength) {
      const auto weight = Float8{Zero<Float>(), static_cast<Float>(0.25),
                                 Half<Float>(), static_cast<Float>(0.75),
                                 One<Float>(),  One<Float>(),
                                 One<Float>(),  One<Float>()};
      const auto f0 = Float8{
          One<Float>(), One<Float>(), One<Float>(), One<Float>(), One<Float>(), Half<Float>(), static_cast<Float>(0.25),
          Zero<Float>()
      };
      const auto reflectance = brdf::SpecularFresnel::opaque(weight, f0).reflectance(One<Float4>());
      Assert::AreEqual(Zero<Float>(), x1(reflectance), static_cast<Float>(1e-6), L"lane 0", LINE_INFO());
      Assert::AreEqual(Half<Float>(), x3(reflectance), static_cast<Float>(1e-6), L"lane 2", LINE_INFO());
      Assert::AreEqual(Half<Float>(), x6(reflectance), static_cast<Float>(1e-6), L"lane 5", LINE_INFO());
      Assert::AreEqual(Zero<Float>(), x8(reflectance), static_cast<Float>(1e-6), L"lane 7", LINE_INFO());
    }

    TEST_METHOD(cosinesOutsideTheUnitRangeAreClamped) {
      // a smoothed normal can face away from the viewer: no reflectance above the weight
      const auto lobe = brdf::SpecularFresnel::opaque(constant(One<Float>()), constant(static_cast<Float>(0.04)));
      Assert::AreEqual(
          One<Float>(), x1(lobe.reflectance(Float4(static_cast<Float>(-0.1)))), static_cast<Float>(1e-6), L"below 0",
          LINE_INFO()
      );
      Assert::AreEqual(
          static_cast<Float>(0.04), x1(lobe.reflectance(Float4(static_cast<Float>(1.0001)))), static_cast<Float>(1e-6),
          L"above 1", LINE_INFO()
      );
    }

    TEST_METHOD(opaqueLobeOfF0ZeroReflectsNothingEvenAtGrazingAngles) {
      // Schlick's (1 - cos)^5 doesn't vanish for F0 = 0
      const auto lobe = brdf::SpecularFresnel::opaque(constant(One<Float>()), constant(Zero<Float>()));
      Assert::AreEqual(Zero<Float>(), x1(lobe.reflectance(Float4(static_cast<Float>(0.01)))), L"grazing", LINE_INFO());
      Assert::AreEqual(Zero<Float>(), x1(lobe.reflectance(Half<Float4>())), L"oblique", LINE_INFO());
    }

    TEST_METHOD(lobeReflectsWithAWeightAndAReflectance) {
      const auto glass = RefractionIndices::refractionEta(RefractionIndices::Vacuum, RefractionIndices::Glass);
      const auto vacuum = RefractionIndices::refractionEta(RefractionIndices::Vacuum, RefractionIndices::Vacuum);
      Assert::IsFalse(brdf::SpecularFresnel().reflects(), L"default", LINE_INFO());
      Assert::IsTrue(
          brdf::SpecularFresnel::opaque(constant(One<Float>()), constant(static_cast<Float>(0.04))).reflects(), L"F0",
          LINE_INFO()
      );
      Assert::IsFalse(
          brdf::SpecularFresnel::opaque(constant(One<Float>()), constant(Zero<Float>())).reflects(), L"F0 0",
          LINE_INFO()
      );
      Assert::IsFalse(
          brdf::SpecularFresnel::opaque(constant(Zero<Float>()), constant(Half<Float>())).reflects(), L"weight 0",
          LINE_INFO()
      );
      Assert::IsTrue(brdf::SpecularFresnel::dielectricInterface(constant(One<Float>()), glass).reflects(), L"glass",
                     LINE_INFO());
      Assert::IsFalse(brdf::SpecularFresnel::dielectricInterface(constant(One<Float>()), vacuum).reflects(), L"vacuum",
                      LINE_INFO());
      Assert::IsTrue(brdf::SpecularFresnel::dielectricInterface(constant(One<Float>()), glass).isDielectric(),
                     L"dielectric", LINE_INFO());
    }

    TEST_METHOD(angularTermsOfEightCosinesGiveTheirReflectances) {
      // an opaque lobe, one with an edge term and a dielectric lobe (out of glass: some cosines beyond the critical
      // angle), cosines beyond [0, 1] among them
      const auto cosines = Float8(
          static_cast<Float>(-0.2), Zero<Float>(), static_cast<Float>(0.1), static_cast<Float>(0.35),
          static_cast<Float>(0.6), static_cast<Float>(0.8), One<Float>(), static_cast<Float>(1.3)
      );
      alignas(YMM_ALIGNMENT) Float lanes[8];
      store(cosines, lanes);
      const auto leaving = RefractionIndices::refractionEta(RefractionIndices::Glass, RefractionIndices::Vacuum);
      const auto f0 = Float8(
          static_cast<Float>(0.04), static_cast<Float>(0.1), static_cast<Float>(0.2), static_cast<Float>(0.3),
          Half<Float>(), static_cast<Float>(0.7), static_cast<Float>(0.9), One<Float>()
      );
      const brdf::SpecularFresnel lobes[3] = {
          brdf::SpecularFresnel::opaque(constant(Half<Float>()), f0),
          brdf::SpecularFresnel::opaque(constant(Half<Float>()), f0, f0 * constant(static_cast<Float>(0.9))),
          brdf::SpecularFresnel::dielectricInterface(constant(static_cast<Float>(0.8)), leaving)
      };
      for (const auto &lobe : lobes) {
        const auto terms = lobe.angularTerms(cosines);
        for (auto lane = Zero<ASizeT>(); lane < Float8::SIZE; ++lane) {
          const auto expected = lobe.reflectance(Float4(lanes[lane]));
          const auto actual = lobe.reflectanceOf(terms[lane]);
          Assert::AreEqual(x1(expected), x1(actual), static_cast<Float>(1e-6), L"first wavelength", LINE_INFO());
          Assert::AreEqual(x8(expected), x8(actual), static_cast<Float>(1e-6), L"last wavelength", LINE_INFO());
        }
      }
    }

    TEST_METHOD(angularTermsOfADispersiveInterfaceGiveEachWavelengthsReflectance) {
      // out of dense flint glass, whose shorter wavelengths reflect totally at cosines where the longer don't (0.835:
      // between the critical angles of the indices 1.86 and 1.775): each sample's reflectance is each wavelength's at
      // its cosine, not the d line's at every wavelength
      const auto cosines = Float8(
          static_cast<Float>(-0.2), Zero<Float>(), static_cast<Float>(0.1), static_cast<Float>(0.35),
          static_cast<Float>(0.835), static_cast<Float>(0.9), One<Float>(), static_cast<Float>(1.3)
      );
      const auto leaving = RefractionIndices::refractionEta(RefractionIndices::Glass, RefractionIndices::Vacuum);
      const auto indices = Float8(
          Float4(static_cast<Float>(1.86), static_cast<Float>(1.83), static_cast<Float>(1.81), static_cast<Float>(1.8)),
          Float4(
              static_cast<Float>(1.79), static_cast<Float>(1.785), static_cast<Float>(1.78), static_cast<Float>(1.775)
          )
      );
      const auto weight = static_cast<Float>(0.8);
      const auto lobe =
          brdf::SpecularFresnel::dispersiveInterface(constant(weight), leaving, indices, One<Float8>() / indices);
      const auto terms = lobe.angularTerms(cosines);
      for (auto sample = Zero<ASizeT>(); sample < Float8::SIZE; ++sample) {
        const auto expected = lobe.reflectance(Float4(cosines[sample]));
        const auto actual = lobe.reflectanceOf(terms[sample]);
        for (auto lane = Zero<ASizeT>(); lane < Float8::SIZE; ++lane) {
          Assert::AreEqual(expected[lane], actual[lane], static_cast<Float>(1e-6), L"its wavelength's", LINE_INFO());
        }
      }
      const auto between = lobe.reflectanceOf(terms[4]);
      Assert::AreEqual(weight, x1(between), static_cast<Float>(1e-6), L"the shortest reflects totally", LINE_INFO());
      Assert::IsTrue(x8(between) < Half<Float>() * weight, L"the longest refracts", LINE_INFO());
    }

    TEST_METHOD(reflectanceAtGivesEachWavelengthItsOwnCosine) {
      // a dielectric interface and a dispersive one out of dense flint glass (its shorter wavelengths reflect totally
      // at cosines where the longer don't), each wavelength at a cosine of its own, cosines beyond [0, 1] among them:
      // each lane is the reflectance at its cosine
      const auto cosines = Float8(
          static_cast<Float>(-0.2), Zero<Float>(), static_cast<Float>(0.1), static_cast<Float>(0.35),
          static_cast<Float>(0.6), static_cast<Float>(0.8), One<Float>(), static_cast<Float>(1.3)
      );
      const auto leaving = RefractionIndices::refractionEta(RefractionIndices::Glass, RefractionIndices::Vacuum);
      const auto indices = Float8(
          Float4(static_cast<Float>(1.86), static_cast<Float>(1.83), static_cast<Float>(1.81), static_cast<Float>(1.8)),
          Float4(
              static_cast<Float>(1.79), static_cast<Float>(1.785), static_cast<Float>(1.78), static_cast<Float>(1.775)
          )
      );
      const brdf::SpecularFresnel lobes[2] = {
          brdf::SpecularFresnel::dielectricInterface(constant(static_cast<Float>(0.8)), leaving),
          brdf::SpecularFresnel::dispersiveInterface(
              constant(static_cast<Float>(0.8)), leaving, indices, One<Float8>() / indices
          )
      };
      for (const auto &lobe : lobes) {
        const auto actual = lobe.reflectanceAt(cosines);
        for (auto lane = Zero<ASizeT>(); lane < Float8::SIZE; ++lane) {
          Assert::AreEqual(lobe.reflectance(Float4(cosines[lane]))[lane], actual[lane], static_cast<Float>(1e-6),
                           L"its cosine's", LINE_INFO());
        }
      }
    }
  };
}
