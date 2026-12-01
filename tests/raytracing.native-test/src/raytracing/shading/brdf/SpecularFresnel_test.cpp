#include "raytracing_tests.h"

#include <raytracing/common/RefractionIndices.h>
#include <raytracing/shading/brdf/SpecularFresnel.h>
#include <raytracing/shading/brdf/fresnel_reflectance.h>
#include <raytracing/shading/brdf/ggx.h>

#include <cmath>

namespace raytracer::test {
  TEST_CLASS(SpecularFresnelTest) {
    static spectral::SpectralVector constant(const Float value) {
      return spectral::SpectralVector(value);
    }

  public:
    TEST_METHOD(opaqueLobeIsTheWeightTimesSchlicksApproximationOfF0) {
      const auto lobe = brdf::SpecularFresnel::opaque(constant(0.5f), constant(0.04f));
      const auto expected = 0.5f * (0.04f + 0.96f * std::pow(0.4f, 5.0f));
      Assert::AreEqual(expected, x1(lobe.reflectance(Float4(0.6f))), 1e-6f, L"lane 0", LINE_INFO());
      Assert::AreEqual(expected, x8(lobe.reflectance(Float4(0.6f))), 1e-6f, L"lane 7", LINE_INFO());
    }

    TEST_METHOD(dielectricLobeIsTheWeightTimesTheIndicesFresnelReflectance) {
      const auto eta = RefractionIndices::refractionEta(RefractionIndices::Vacuum, RefractionIndices::Glass);
      const auto lobe = brdf::SpecularFresnel::dielectricInterface(constant(0.5f), eta);
      for (const auto cosine : {1.0f, 0.7f, 0.2f}) {
        const auto expected = 0.5f * x(brdf::fresnelReflectance(false, Float4(cosine), eta));
        Assert::AreEqual(expected, x1(lobe.reflectance(Float4(cosine))), 1e-6f, L"cosine", LINE_INFO());
      }
    }

    TEST_METHOD(dielectricLobeReflectsItsWeightBeyondTheCriticalAngle) {
      // leaving glass at 60 degrees, beyond the critical angle of 41.8 degrees; at 30 degrees it transmits
      const auto eta = RefractionIndices::refractionEta(RefractionIndices::Glass, RefractionIndices::Vacuum);
      const auto lobe = brdf::SpecularFresnel::dielectricInterface(constant(0.8f), eta);
      Assert::AreEqual(0.8f, x1(lobe.reflectance(Float4(0.5f))), 1e-6f, L"total reflection", LINE_INFO());
      Assert::IsTrue(x1(lobe.reflectance(Float4(0.866f))) < 0.1f, L"transmits", LINE_INFO());
    }

    TEST_METHOD(weightIsClampedToOne) {
      // a weight above 1 (Smits' white before spectral::rgbToReflectance: 1.06) reflects no more than all
      const auto lobe = brdf::SpecularFresnel::opaque(constant(1.06f), constant(1.0f));
      Assert::AreEqual(1.0f, x1(lobe.reflectance(Float4(0.5f))), 1e-6f, L"at most 1", LINE_INFO());
    }

    TEST_METHOD(weightAndF0ArePerWavelength) {
      const auto weight = Float8{0.0f, 0.25f, 0.5f, 0.75f, 1.0f, 1.0f, 1.0f, 1.0f};
      const auto f0 = Float8{1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0.5f, 0.25f, 0.0f};
      const auto reflectance = brdf::SpecularFresnel::opaque(weight, f0).reflectance(One<Float4>());
      Assert::AreEqual(0.0f, x1(reflectance), 1e-6f, L"lane 0", LINE_INFO());
      Assert::AreEqual(0.5f, x3(reflectance), 1e-6f, L"lane 2", LINE_INFO());
      Assert::AreEqual(0.5f, x6(reflectance), 1e-6f, L"lane 5", LINE_INFO());
      Assert::AreEqual(0.0f, x8(reflectance), 1e-6f, L"lane 7", LINE_INFO());
    }

    TEST_METHOD(cosinesOutsideTheUnitRangeAreClamped) {
      // a smoothed normal can face away from the viewer: no reflectance above the weight
      const auto lobe = brdf::SpecularFresnel::opaque(constant(1.0f), constant(0.04f));
      Assert::AreEqual(1.0f, x1(lobe.reflectance(Float4(-0.1f))), 1e-6f, L"below 0", LINE_INFO());
      Assert::AreEqual(0.04f, x1(lobe.reflectance(Float4(1.0001f))), 1e-6f, L"above 1", LINE_INFO());
    }

    TEST_METHOD(opaqueLobeOfF0ZeroReflectsNothingEvenAtGrazingAngles) {
      // Schlick's (1 - cos)^5 doesn't vanish for F0 = 0
      const auto lobe = brdf::SpecularFresnel::opaque(constant(1.0f), constant(0.0f));
      Assert::AreEqual(0.0f, x1(lobe.reflectance(Float4(0.01f))), L"grazing", LINE_INFO());
      Assert::AreEqual(0.0f, x1(lobe.reflectance(Float4(0.5f))), L"oblique", LINE_INFO());
    }

    TEST_METHOD(lobeReflectsWithAWeightAndAReflectance) {
      const auto glass = RefractionIndices::refractionEta(RefractionIndices::Vacuum, RefractionIndices::Glass);
      const auto vacuum = RefractionIndices::refractionEta(RefractionIndices::Vacuum, RefractionIndices::Vacuum);
      Assert::IsFalse(brdf::SpecularFresnel().reflects(), L"default", LINE_INFO());
      Assert::IsTrue(brdf::SpecularFresnel::opaque(constant(1.0f), constant(0.04f)).reflects(), L"F0", LINE_INFO());
      Assert::IsFalse(brdf::SpecularFresnel::opaque(constant(1.0f), constant(0.0f)).reflects(), L"F0 0", LINE_INFO());
      Assert::IsFalse(brdf::SpecularFresnel::opaque(constant(0.0f), constant(0.5f)).reflects(), L"weight 0",
                      LINE_INFO());
      Assert::IsTrue(brdf::SpecularFresnel::dielectricInterface(constant(1.0f), glass).reflects(), L"glass",
                     LINE_INFO());
      Assert::IsFalse(brdf::SpecularFresnel::dielectricInterface(constant(1.0f), vacuum).reflects(), L"vacuum",
                      LINE_INFO());
      Assert::IsTrue(brdf::SpecularFresnel::dielectricInterface(constant(1.0f), glass).isDielectric(),
                     L"dielectric", LINE_INFO());
    }

    TEST_METHOD(angularTermsOfEightCosinesGiveTheirReflectances) {
      // an opaque and a dielectric lobe (out of glass: some cosines beyond the critical angle), cosines beyond [0, 1]
      // among them
      const auto cosines = Float8(-0.2f, 0.0f, 0.1f, 0.35f, 0.6f, 0.8f, 1.0f, 1.3f);
      alignas(YMM_ALIGNMENT) Float lanes[8];
      store(cosines, lanes);
      const auto leaving = RefractionIndices::refractionEta(RefractionIndices::Glass, RefractionIndices::Vacuum);
      const brdf::SpecularFresnel lobes[2] = {
          brdf::SpecularFresnel::opaque(constant(0.5f), Float8(0.04f, 0.1f, 0.2f, 0.3f, 0.5f, 0.7f, 0.9f, 1.0f)),
          brdf::SpecularFresnel::dielectricInterface(constant(0.8f), leaving)
      };
      for (const auto &lobe : lobes) {
        alignas(YMM_ALIGNMENT) Float terms[8];
        store(lobe.angularTerms(cosines), terms);
        for (auto lane = 0; lane < 8; ++lane) {
          const auto expected = lobe.reflectance(Float4(lanes[lane]));
          const auto actual = lobe.reflectanceOf(terms[lane]);
          Assert::AreEqual(x1(expected), x1(actual), 1e-6f, L"first wavelength", LINE_INFO());
          Assert::AreEqual(x8(expected), x8(actual), 1e-6f, L"last wavelength", LINE_INFO());
        }
      }
    }
  };
}
