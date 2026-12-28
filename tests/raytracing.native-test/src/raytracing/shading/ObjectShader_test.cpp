#include "raytracing_tests.h"

#include <raytracing/common/float_array.h>
#include <raytracing/scene/SceneObject.h>
#include <raytracing/shading/SpectralContext.h>
#include <raytracing/shading/shaders/ConstShader.h>
#include <raytracing/shading/shaders/IntersectionNormalShader.h>
#include <raytracing/shading/spectral/CumulativeSpectrum.h>

#include <initializer_list>
#include <limits>
#include <memory>
#include <utility>
#include <vector>

namespace raytracer::test {
  TEST_CLASS(ObjectShaderTest) {
    using ConstMaterialShader = ConstShader<ObjectShader, FacetIntersection, Float4>;

    // A shader of one value that isn't a ConstShader: the object doesn't prepare its channel
    class UniformShader final : public ObjectShader::MaterialShader {
      Float4 value;

    public:
      explicit UniformShader(const Float4 &valueIn) noexcept : value(valueIn) {}

      [[nodiscard]] Float4 sample(const ObjectShader &, const FacetIntersection &) const noexcept override {
        return value;
      }
    };

    // A material of these channel values, each a constant or a uniform shader
    template <typename ChannelShader>
    static ObjectShader::Material materialOf(const std::vector<Float4> &values) {
      ObjectShader::Material material;
      material.diffusion = std::make_unique<ChannelShader>(values[0]);
      material.reflectance = std::make_unique<ChannelShader>(values[1]);
      material.specular = std::make_unique<ChannelShader>(values[2]);
      material.roughness = std::make_unique<ChannelShader>(Half<Float4>());
      material.transmittance = std::make_unique<ChannelShader>(values[3]);
      material.refractionEta = std::make_unique<ChannelShader>(One<Float4>());
      material.emittance = std::make_unique<ChannelShader>(values[4]);
      material.subsurface = std::make_unique<ChannelShader>(values[5]);
      material.translucency = std::make_unique<ChannelShader>(values[6]);
      return material;
    }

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
      material.emittanceSpectrum = {0, true, One<Float4>(), static_cast<Float>(3)};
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
      assertSpectraNear(means * Float8(static_cast<Float>(3)), surface.emittance.data, L"an emittance alone, scaled");
      assertSpectraNear(context.reflectanceFromRGB(grey).data * means, surface.translucency.data, L"translucency");
      assertSpectraNear(surface.diffusion.data, object.diffusionAt(hit, context).data, L"diffusionAt");
      assertSpectraNear(surface.reflectance.data, object.reflectanceAt(hit, context).data, L"reflectanceAt");
      const auto albedo = object.sampleDiffusion(hit);
      Assert::AreEqual(static_cast<Float>(0.4), x(albedo), static_cast<Float>(1e-6), L"the albedo's red", LINE_INFO());
      Assert::AreEqual(static_cast<Float>(0.2), z(albedo), static_cast<Float>(1e-6), L"its blue", LINE_INFO());
    }

    // The metal's share of the diffusion's colour becomes the F0 (glTF's metallic-roughness model); what isn't a share
    // counts as none or all
    TEST_METHOD(theMetalnessTurnsDiffuseLightIntoReflectance)
    {
        const SpectralContext context{static_cast<Float>(437)};
        const auto colour =
            Float4(static_cast<Float>(0.8), static_cast<Float>(0.5), static_cast<Float>(0.2), Zero<Float>());
        const auto coat = zeroW(Float4(static_cast<Float>(0.04)));
        const auto objectOf = [&](std::unique_ptr<const ObjectShader::MaterialShader> metalness)
        {
            const auto none = Zero<Float4>();
            auto material =
                materialOf<ConstMaterialShader>({colour, zeroW(One<Float4>()), coat, none, none, none, none});
            material.metalness = std::move(metalness);
            auto object = std::make_unique<SceneObject>("metal");
            object->setMaterial(std::move(material));
            return object;
        };
        const auto shaded = [&](const SceneObject& object)
        {
            auto hit = SceneIntersection();
            hit.object = &object;
            return object.shade(hit, context);
        };
        const auto plastic = objectOf(nullptr);
        Assert::IsNull(plastic->getMetalnessShader(), L"none", LINE_INFO());
        const auto plain = shaded(*plastic);
        const auto nan = std::numeric_limits<Float>::quiet_NaN();
        for (const auto& [given, share] : std::initializer_list<std::pair<Float, Float>>{
                 {Zero<Float>(), Zero<Float>()},
                 {static_cast<Float>(0.25), static_cast<Float>(0.25)},
                 {One<Float>(), One<Float>()},
                 {Two<Float>(), One<Float>()},
                 {NegativeOne<Float>(), Zero<Float>()},
                 {nan, Zero<Float>()}
             })
        {
            // the sample's x alone
            const auto object = objectOf(
                std::make_unique<UniformShader>(Float4(given, static_cast<Float>(0.7), static_cast<Float>(0.7), nan))
            );
            auto hit = SceneIntersection();
            hit.object = object.get();
            const auto surface = object->shade(hit, context);
            const auto rest = Float8(One<Float>() - share);
            assertSpectraNear(plain.diffusion.data * rest, surface.diffusion.data, L"what is left of the diffusion");
            assertSpectraNear(
                plain.specular.data * rest + plain.diffusion.data * Float8(share), surface.specular.data, L"the F0"
            );
            assertSpectraNear(plain.reflectance.data, surface.reflectance.data, L"the lobe's weight stays");
            assertSpectraNear(surface.diffusion.data, object->diffusionAt(hit, context).data, L"diffusionAt");
            Assert::AreEqual(
                (One<Float>() - share) * static_cast<Float>(0.8), x(object->sampleDiffusion(hit)),
                static_cast<Float>(1e-6), L"the denoiser's albedo", LINE_INFO()
            );
        }
        // set by itself, and taken away again
        const auto object = objectOf(nullptr);
        object->setMetalnessShader(std::make_unique<ConstMaterialShader>(One<Float4>()));
        Assert::IsTrue(allTrue(shaded(*object).diffusion.data == Zero<Float8>()), L"a metal", LINE_INFO());
        object->setMetalnessShader(nullptr);
        Assert::IsTrue(allTrue(shaded(*object).diffusion.data == plain.diffusion.data), L"plastic", LINE_INFO());
    }

    // Constant channels, whose upsampling the object prepares as it takes them, shade as shaders of the same value
    // that it doesn't prepare, bit for bit: its own material, an operand's, and channels set one by one
    TEST_METHOD(constantChannelsShadeAsTheirValues) {
      const std::vector<Float4> values{
          Float4(static_cast<Float>(0.8), static_cast<Float>(0.2), static_cast<Float>(0.1), Zero<Float>()),
          zeroW(Float4(static_cast<Float>(0.04))),
          Float4(static_cast<Float>(0.95), static_cast<Float>(0.64), static_cast<Float>(0.54), Zero<Float>()),
          Float4(static_cast<Float>(0.9), static_cast<Float>(0.35), static_cast<Float>(0.1), Two<Float>()),
          Float4(static_cast<Float>(1.406), static_cast<Float>(0.927), static_cast<Float>(0.532), Zero<Float>()),
          Float4(static_cast<Float>(0.09), static_cast<Float>(0.045), static_cast<Float>(0.02), Zero<Float>()),
          Float4(static_cast<Float>(0.3), static_cast<Float>(0.6), static_cast<Float>(0.1), Zero<Float>())};
      const SpectralContext context{static_cast<Float>(437)};
      SceneObject prepared{"constant"};
      // its own material another: the hit takes the operand's
      prepared.setMaterial(materialOf<ConstMaterialShader>(std::vector<Float4>(values.size(), Zero<Float4>())));
      SceneObject uniform{"uniform"};
      uniform.setMaterial(materialOf<UniformShader>(values));
      std::vector<ObjectShader::Material> operands;
      operands.push_back(materialOf<ConstMaterialShader>(values));
      prepared.setOperandMaterials(std::move(operands));

      const auto assertSame = [&](const SceneObject &object, const UInt_32 material, const wchar_t *message) {
        auto hit = SceneIntersection();
        hit.object = &object;
        hit.material = material;
        auto reference = SceneIntersection();
        reference.object = &uniform;
        const auto surface = object.shade(hit, context);
        const auto expected = uniform.shade(reference, context);
        Assert::IsTrue(allTrue(surface.diffusion.data == expected.diffusion.data), message, LINE_INFO());
        Assert::IsTrue(allTrue(surface.reflectance.data == expected.reflectance.data), message, LINE_INFO());
        Assert::IsTrue(allTrue(surface.specular.data == expected.specular.data), message, LINE_INFO());
        Assert::IsTrue(allTrue(surface.transmittance.data == expected.transmittance.data), message, LINE_INFO());
        Assert::IsTrue(allTrue(surface.emittance.data == expected.emittance.data), message, LINE_INFO());
        Assert::IsTrue(allTrue(surface.subsurface.data == expected.subsurface.data), message, LINE_INFO());
        Assert::IsTrue(allTrue(surface.translucency.data == expected.translucency.data), message, LINE_INFO());
        Assert::IsTrue(allTrue(object.absorptionLengthsAt(hit, context).data == expected.transmittance.data), message,
                       LINE_INFO());
      };
      assertSame(prepared, 1, L"an operand's material");

      SceneObject oneByOne{"one by one"};
      oneByOne.setMaterial(materialOf<ConstMaterialShader>(values));
      oneByOne.setDiffusionShader(std::make_unique<ConstMaterialShader>(values[0]));
      assertSame(oneByOne, 0, L"its own material");
      oneByOne.setTransmittanceShader(std::make_unique<ConstMaterialShader>(Zero<Float4>()));
      auto hit = SceneIntersection();
      hit.object = &oneByOne;
      Assert::IsTrue(allTrue(oneByOne.absorptionLengthsAt(hit, context).data == Zero<Float8>()), L"opaque now",
                     LINE_INFO());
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
