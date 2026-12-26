#include "raytracing_tests.h"

#include <raytracing/common/float_array.h>
#include <raytracing/common/RefractionIndices.h>
#include <raytracing/shading/brdf/SpecularFresnel.h>
#include <raytracing/shading/brdf/ThinFilm.h>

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

    [[nodiscard]] static Float8 visibleWavelengths() {
      return Float8(400, 450, 500, 550, 600, 650, 700, 750);
    }

    TEST_METHOD(aFilmedLobeTakesTheFilmsReflectanceAtEveryWavelength) {
      // oil on water from above and from below, on a dispersive interface too: the reflectance, a sample's term and the
      // reflectance at a cosine per wavelength are all filmReflectance times the weight
      const auto wavelengths = visibleWavelengths();
      const auto oil = static_cast<Float>(1.5);
      const auto thickness = static_cast<Float>(380);
      const auto film = brdf::ThinFilm::of(oil, thickness, wavelengths);
      const auto weight = static_cast<Float>(0.8);
      const auto entering = RefractionIndices::refractionEta(RefractionIndices::Vacuum, RefractionIndices::Water);
      const auto leaving = RefractionIndices::refractionEta(RefractionIndices::Water, RefractionIndices::Vacuum);
      const auto indices = Float8(
          Float4(static_cast<Float>(1.343), static_cast<Float>(1.34), static_cast<Float>(1.337),
                 static_cast<Float>(1.335)),
          Float4(static_cast<Float>(1.333), static_cast<Float>(1.332), static_cast<Float>(1.331),
                 static_cast<Float>(1.33))
      );
      struct Case {
        brdf::SpecularFresnel lobe;
        Float8 etaItoT;
        Float8 etaTtoI;
        Float etaI;
      };
      const Case cases[3] = {
          {brdf::SpecularFresnel::dielectricInterface(constant(weight), entering).filmed(film),
           Float8(x(entering)), Float8(y(entering)), RefractionIndices::Vacuum},
          {brdf::SpecularFresnel::dielectricInterface(constant(weight), leaving).filmed(film), Float8(x(leaving)),
           Float8(y(leaving)), RefractionIndices::Water},
          {brdf::SpecularFresnel::dispersiveInterface(constant(weight), entering, One<Float8>() / indices, indices)
               .filmed(film),
           One<Float8>() / indices, indices, RefractionIndices::Vacuum}
      };
      const auto cosines = Float8(
          static_cast<Float>(-0.2), Zero<Float>(), static_cast<Float>(0.1), static_cast<Float>(0.35),
          static_cast<Float>(0.6), static_cast<Float>(0.8), One<Float>(), static_cast<Float>(1.3)
      );
      for (const auto &[lobe, etaItoT, etaTtoI, etaI] : cases) {
        Assert::IsTrue(lobe.isDielectric(), L"a dielectric's", LINE_INFO());
        const auto ratio = Float8(sqr(oil / etaI));
        const auto phases = Float8(static_cast<Float>(4) * Pi<Float>() * thickness * etaI) / wavelengths;
        const auto terms = lobe.angularTerms(cosines);
        const auto each = lobe.reflectanceAt(cosines);
        for (auto sample = Zero<ASizeT>(); sample < Float8::SIZE; ++sample) {
          const auto expected =
              Float8(weight) * filmReflectance(Float8(cosines[sample]), etaItoT, etaTtoI, ratio, phases);
          const auto reflectance = lobe.reflectance(Float4(cosines[sample]));
          const auto ofTerm = lobe.reflectanceOf(terms[sample]);
          for (auto lane = Zero<ASizeT>(); lane < Float8::SIZE; ++lane) {
            Assert::AreEqual(expected[lane], reflectance[lane], static_cast<Float>(1e-6), L"reflectance", LINE_INFO());
            Assert::AreEqual(expected[lane], ofTerm[lane], static_cast<Float>(1e-6), L"a sample's", LINE_INFO());
          }
          Assert::AreEqual(expected[sample], each[sample], static_cast<Float>(1e-6), L"its own cosine's", LINE_INFO());
        }
      }
    }

    TEST_METHOD(aSoapFilmInAirReflects) {
      // a bubble: air on both sides of the film; at normal incidence at most ((n^2 - 1) / (n^2 + 1))^2, in colours
      const auto air = RefractionIndices::refractionEta(RefractionIndices::Vacuum, RefractionIndices::Vacuum);
      const auto bare = brdf::SpecularFresnel::dielectricInterface(constant(One<Float>()), air);
      Assert::IsFalse(bare.reflects(), L"air alone", LINE_INFO());
      const auto soap = static_cast<Float>(1.33);
      const auto film = bare.filmed(brdf::ThinFilm::of(soap, static_cast<Float>(300), visibleWavelengths()));
      Assert::IsTrue(film.reflects(), L"the film", LINE_INFO());
      const auto most = sqr((sqr(soap) - One<Float>()) / (sqr(soap) + One<Float>()));
      const auto reflectance = film.reflectance(One<Float4>());
      Assert::IsTrue(spectral::spectralMax(reflectance) <= most + static_cast<Float>(1e-6), L"at most", LINE_INFO());
      Assert::IsTrue(spectral::spectralMax(reflectance) > Half<Float>() * most, L"bright somewhere", LINE_INFO());
      Assert::IsTrue(
          spectral::spectralMax(-reflectance) > static_cast<Float>(-0.1) * most, L"dark somewhere", LINE_INFO()
      );
      // a film of air in air is none, and one without weight
      Assert::IsFalse(bare.filmed(brdf::ThinFilm::of(One<Float>(), static_cast<Float>(300), visibleWavelengths()))
                          .reflects(), L"air in air", LINE_INFO());
      Assert::IsFalse(brdf::SpecularFresnel::dielectricInterface(constant(Zero<Float>()), air)
                          .filmed(brdf::ThinFilm::of(soap, static_cast<Float>(300), visibleWavelengths())).reflects(),
                      L"no weight", LINE_INFO());
    }

    TEST_METHOD(aFilmsAlbedoIsWhatASmoothSurfaceReflects) {
      // the albedo at an angle is the reflectance there (the tables' least roughness is a mirror's), in lanes too, and
      // the average its mean over the hemisphere weighed by the cosine
      const auto glass = RefractionIndices::refractionEta(RefractionIndices::Vacuum, RefractionIndices::Glass);
      for (const auto thickness : floatArray({120, 400, 900})) {
        const auto lobe =
            brdf::SpecularFresnel::dielectricInterface(constant(One<Float>()), glass)
                .filmed(brdf::ThinFilm::of(static_cast<Float>(2), thickness, visibleWavelengths()));
        const auto cosines = Float8(
            static_cast<Float>(0.15), static_cast<Float>(0.3), static_cast<Float>(0.4), Half<Float>(),
            static_cast<Float>(0.6), static_cast<Float>(0.75), static_cast<Float>(0.9), One<Float>()
        );
        const auto terms = lobe.albedoTerms(cosines, Zero<Float>());
        for (auto direction = Zero<ASizeT>(); direction < Float8::SIZE; ++direction) {
          const auto expected = lobe.reflectance(Float4(cosines[direction]));
          const auto albedo = lobe.directionalAlbedo(cosines[direction], Zero<Float>());
          const auto inLanes = lobe.directionalAlbedoOf(terms, direction);
          for (auto lane = Zero<ASizeT>(); lane < Float8::SIZE; ++lane) {
            Assert::AreEqual(expected[lane], albedo[lane], static_cast<Float>(0.004), L"directional", LINE_INFO());
            Assert::AreEqual(albedo[lane], inLanes[lane], static_cast<Float>(1e-5), L"in lanes", LINE_INFO());
          }
        }
        // the midpoints of 512 strata of the squared cosine
        constexpr ASizeT Strata = 512;
        auto mean = Zero<Float8>();
        for (auto stratum = Zero<ASizeT>(); stratum < Strata; ++stratum) {
          const auto squared = (static_cast<Float>(stratum) + Half<Float>()) / static_cast<Float>(Strata);
          mean += lobe.reflectance(Float4(vectorization::sqrt(squared)));
        }
        const auto average = lobe.averageAlbedo(Zero<Float>());
        for (auto lane = Zero<ASizeT>(); lane < Float8::SIZE; ++lane) {
          Assert::AreEqual(
              mean[lane] / static_cast<Float>(Strata), average[lane], static_cast<Float>(0.012), L"average",
              LINE_INFO()
          );
        }
      }
    }
  };
}
