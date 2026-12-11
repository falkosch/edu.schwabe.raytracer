#include "raytracing_tests.h"

#include <raytracing/common/float_array.h>
#include <raytracing/scene/SceneObject.h>
#include <raytracing/shading/SpectralContext.h>
#include <raytracing/shading/shaders/ConstShader.h>
#include <raytracing/shading/shaders/IntersectionNormalShader.h>
#include <raytracing/shading/spectral/CumulativeSpectrum.h>

#include <memory>
#include <vector>

namespace raytracer::test {
  TEST_CLASS(ObjectShaderTest) {
    using ConstMaterialShader = ConstShader<ObjectShader, FacetIntersection, Float4>;

    static ObjectShader::Material materialOf(const Float4 &transmittance) {
      ObjectShader::Material material;
      material.transmittance = std::make_unique<ConstMaterialShader>(transmittance);
      return material;
    }

    static void assertSpectraNear(const Float8 &expected, const Float8 &actual, const wchar_t *message) {
      for (auto lane = Zero<ASizeT>(); lane < 8; ++lane) {
        Assert::AreEqual(expected[lane], actual[lane], static_cast<Float>(1e-6) * std::abs(expected[lane]), message,
                         LINE_INFO());
      }
    }

  public:
    TEST_METHOD(anObjectWithoutATransmittanceDoesntTransmit) {
      const SceneObject object{"test"};
      Assert::IsFalse(object.mayTransmit(), L"no channel", LINE_INFO());
    }

    TEST_METHOD(aConstantTransmitsWithAbsorptionLengths) {
      SceneObject object{"test"};
      object.setTransmittanceShader(std::make_unique<ConstMaterialShader>(Zero<Float4>()));
      Assert::IsFalse(object.mayTransmit(), L"none", LINE_INFO());
      // a dielectric's reference distance in w is no length
      object.setTransmittanceShader(std::make_unique<ConstMaterialShader>(OneW<Float4>()));
      Assert::IsFalse(object.mayTransmit(), L"a distance alone", LINE_INFO());
      object.setTransmittanceShader(std::make_unique<ConstMaterialShader>(OneZ<Float4>()));
      Assert::IsTrue(object.mayTransmit(), L"in one channel", LINE_INFO());
      object.setMaterial(materialOf(Zero<Float4>()));
      Assert::IsFalse(object.mayTransmit(), L"a material without", LINE_INFO());
    }

    TEST_METHOD(anyOtherShaderMayTransmit) {
      SceneObject object{"test"};
      object.setTransmittanceShader(std::make_unique<IntersectionNormalShader>());
      Assert::IsTrue(object.mayTransmit(), L"a shader that varies", LINE_INFO());
    }

    // A channel's measured spectrum: alone, the context's means of it; in a product, the shader's RGB upsampled times
    // it, the spectrum's colour multiplying the diffusion's RGB (the albedo the denoiser takes); none, the RGB alone
    TEST_METHOD(aChannelsMeasuredSpectrumShadesIt) {
      const auto measured = std::make_shared<const spectral::CumulativeSpectrum>(spectral::CumulativeSpectrum::measured(
          static_cast<Float>(400), static_cast<Float>(100), floatArray({0.2, 0.6, 1.0, 0.4})));
      constexpr auto Bandwidth = static_cast<Float>(6.25);
      const std::vector<std::unique_ptr<LightInfo>> lights;
      const SpectralContext context{static_cast<Float>(437), RGBS{}, lights, Bandwidth, {measured}};
      const auto means = measured->meanAt(context.wavelengths, Bandwidth);
      const auto grey = zeroW(Half<Float4>());
      const auto colour =
          Float4(static_cast<Float>(0.8), static_cast<Float>(0.6), static_cast<Float>(0.4), One<Float>());

      ObjectShader::Material material;
      material.diffusion = std::make_unique<ConstMaterialShader>(grey);
      material.diffusionSpectrum = {0, false, colour};
      material.reflectance = std::make_unique<ConstMaterialShader>(zeroW(One<Float4>()));
      material.reflectanceSpectrum = {0, true};
      material.specular = std::make_unique<ConstMaterialShader>(grey);
      material.roughness = std::make_unique<ConstMaterialShader>(One<Float4>());
      material.transmittance = std::make_unique<ConstMaterialShader>(Zero<Float4>());
      material.refractionEta = std::make_unique<ConstMaterialShader>(One<Float4>());
      material.emittance = std::make_unique<ConstMaterialShader>(grey);
      material.emittanceSpectrum = {0, true};
      material.translucency = std::make_unique<ConstMaterialShader>(grey);
      material.translucencySpectrum = {0, false, colour};
      SceneObject object{"test"};
      object.setMaterial(std::move(material));
      auto hit = SceneIntersection();
      hit.object = &object;

      const auto surface = object.shade(hit, context);
      assertSpectraNear(context.reflectanceFromRGB(grey).data * means, surface.diffusion.data, L"a product");
      assertSpectraNear(means, surface.reflectance.data, L"alone");
      assertSpectraNear(context.reflectanceFromRGB(grey).data, surface.specular.data, L"none");
      assertSpectraNear(means, surface.emittance.data, L"an emittance alone");
      assertSpectraNear(context.reflectanceFromRGB(grey).data * means, surface.translucency.data, L"translucency");
      assertSpectraNear(surface.diffusion.data, object.diffusionAt(hit, context).data, L"diffusionAt");
      assertSpectraNear(surface.reflectance.data, object.reflectanceAt(hit, context).data, L"reflectanceAt");
      const auto albedo = object.sampleDiffusion(hit);
      Assert::AreEqual(static_cast<Float>(0.4), x(albedo), static_cast<Float>(1e-6), L"the albedo's red", LINE_INFO());
      Assert::AreEqual(static_cast<Float>(0.2), z(albedo), static_cast<Float>(1e-6), L"its blue", LINE_INFO());
    }

    TEST_METHOD(anOperandsMaterialMayTransmit) {
      SceneObject object{"test"};
      object.setMaterial(materialOf(Zero<Float4>()));
      std::vector<ObjectShader::Material> operands;
      operands.push_back(materialOf(Zero<Float4>()));
      operands.push_back(materialOf(OneX<Float4>()));
      object.setOperandMaterials(std::move(operands));
      Assert::IsTrue(object.mayTransmit(), L"the second operand's", LINE_INFO());
      object.setOperandMaterials({});
      Assert::IsFalse(object.mayTransmit(), L"without the operands", LINE_INFO());
    }
  };
}
