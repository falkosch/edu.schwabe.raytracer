#include "scenemodel_tests.h"

namespace scenemodel::test
{
    namespace
    {
        Float value(const ChannelModel& channel)
        {
            Assert::IsTrue(channel.kind == ChannelKind::Constant, L"a constant", LINE_INFO());
            return channel.color.values[0];
        }
    }

    TEST_CLASS (MaterialModelTest)
    {
        public
        :
        TEST_METHOD(typesSetTheirChannels)
        {
            MaterialModel material;
            material.color = Color::grey(Half<Float>());
            material.specular = static_cast<Float>(0.04);
            material.roughness = static_cast<Float>(0.3);

            material.type = MaterialType::Matte;
            Assert::AreEqual(
                Half<Float>(), value(material.effectiveChannel(MaterialChannel::Diffusion)), L"matte diffusion",
                LINE_INFO()
            );
            Assert::AreEqual(
                Zero<Float>(), value(material.effectiveChannel(MaterialChannel::Reflectance)), L"matte lobe off",
                LINE_INFO()
            );
            Assert::AreEqual(
                One<Float>(), value(material.effectiveChannel(MaterialChannel::Roughness)), L"matte roughness",
                LINE_INFO()
            );

            material.type = MaterialType::Plastic;
            Assert::AreEqual(
                static_cast<Float>(0.04), value(material.effectiveChannel(MaterialChannel::Specular)), L"plastic F0",
                LINE_INFO()
            );
            Assert::AreEqual(
                static_cast<Float>(0.3), value(material.effectiveChannel(MaterialChannel::Roughness)),
                L"plastic roughness", LINE_INFO()
            );

            material.type = MaterialType::Metal;
            Assert::AreEqual(
                Zero<Float>(), value(material.effectiveChannel(MaterialChannel::Diffusion)), L"no diffusion",
                LINE_INFO()
            );
            Assert::AreEqual(
                Half<Float>(), value(material.effectiveChannel(MaterialChannel::Specular)), L"metal F0", LINE_INFO()
            );

            material.type = MaterialType::Dielectric;
            material.ior = OneHalf<Float>();
            material.absorption = Float3(One<Float>(), Two<Float>(), static_cast<Float>(3));
            Assert::AreEqual(
                static_cast<Float>(0.04), value(material.effectiveChannel(MaterialChannel::Specular)),
                static_cast<Float>(1e-6), L"F0 of glass", LINE_INFO()
            );
            Assert::AreEqual(
                static_cast<Float>(3), material.effectiveChannel(MaterialChannel::Transmittance).color.values[2],
                L"absorption lengths", LINE_INFO()
            );

            Assert::AreEqual(
                Zero<Float>(), value(material.effectiveChannel(MaterialChannel::Subsurface)), L"no scattering",
                LINE_INFO()
            );

            material.type = MaterialType::Subsurface;
            material.scattering = Float3(One<Float>(), Two<Float>(), static_cast<Float>(3));
            Assert::AreEqual(
                Half<Float>(), value(material.effectiveChannel(MaterialChannel::Diffusion)), L"subsurface albedo",
                LINE_INFO()
            );
            Assert::AreEqual(
                One<Float>(), value(material.effectiveChannel(MaterialChannel::Reflectance)), L"its clear coat",
                LINE_INFO()
            );
            Assert::AreEqual(
                static_cast<Float>(0.04), value(material.effectiveChannel(MaterialChannel::Specular)),
                L"subsurface F0", LINE_INFO()
            );
            Assert::AreEqual(
                static_cast<Float>(0.3), value(material.effectiveChannel(MaterialChannel::Roughness)),
                L"subsurface roughness", LINE_INFO()
            );
            Assert::AreEqual(
                static_cast<Float>(3), material.effectiveChannel(MaterialChannel::Subsurface).color.values[2],
                L"scattering lengths", LINE_INFO()
            );
            Assert::AreEqual(
                Zero<Float>(), value(material.effectiveChannel(MaterialChannel::Transmittance)), L"opaque",
                LINE_INFO()
            );

            material.type = MaterialType::Emissive;
            Assert::AreEqual(Half<Float>(), value(material.effectiveChannel(MaterialChannel::Emittance)), L"emittance",
                             LINE_INFO());
            Assert::AreEqual(
                Zero<Float>(), value(material.effectiveChannel(MaterialChannel::Diffusion)), L"no diffusion",
                LINE_INFO()
            );
        }

        static MaterialModel given()
        {
            MaterialModel material;
            material.type = MaterialType::Dielectric;
            material.color =
                Color::linearSRGB(static_cast<Float>(0.2), static_cast<Float>(0.4), static_cast<Float>(0.6));
            material.specular = static_cast<Float>(0.05);
            material.roughness = static_cast<Float>(0.3);
            material.ior = OneHalf<Float>();
            material.absorption = Float3(One<Float>(), Two<Float>(), static_cast<Float>(3));
            material.scattering = Float3(static_cast<Float>(0.1), static_cast<Float>(0.2), static_cast<Float>(0.3));
            material.channelOverride(MaterialChannel::Roughness) = ChannelModel::image("checker");
            return material;
        }

        // Every member counts in ==, and every component of the absorption
        TEST_METHOD(equalsItsCopy)
        {
            const auto copy = given();
            Assert::IsTrue(copy == given(), L"equal", LINE_INFO());
            Assert::IsFalse(copy != given(), L"not unequal", LINE_INFO());
            Assert::IsTrue(MaterialModel{} == MaterialModel{}, L"defaults", LINE_INFO());
        }

        TEST_METHOD(differsByType)
        {
            {
                auto changed = given();
                changed.type = MaterialType::Metal;
                Assert::IsFalse(changed == given(), L"changed.type = MaterialType::Metal;", LINE_INFO());
                Assert::IsTrue(changed != given(), L"changed.type = MaterialType::Metal;", LINE_INFO());
            }
        }

        TEST_METHOD(differsByColor)
        {
            {
                auto changed = given();
                changed.color = Color::grey(Half<Float>());
                Assert::IsFalse(changed == given(), L"changed.color = Color::grey(Half<Float>());", LINE_INFO());
                Assert::IsTrue(changed != given(), L"changed.color = Color::grey(Half<Float>());", LINE_INFO());
            }
        }

        TEST_METHOD(differsBySpecular)
        {
            {
                auto changed = given();
                changed.specular += One<Float>();
                Assert::IsFalse(changed == given(), L"changed.specular += One<Float>();", LINE_INFO());
                Assert::IsTrue(changed != given(), L"changed.specular += One<Float>();", LINE_INFO());
            }
        }

        TEST_METHOD(differsByRoughness)
        {
            {
                auto changed = given();
                changed.roughness += One<Float>();
                Assert::IsFalse(changed == given(), L"changed.roughness += One<Float>();", LINE_INFO());
                Assert::IsTrue(changed != given(), L"changed.roughness += One<Float>();", LINE_INFO());
            }
        }

        TEST_METHOD(differsByIor)
        {
            {
                auto changed = given();
                changed.ior += One<Float>();
                Assert::IsFalse(changed == given(), L"changed.ior += One<Float>();", LINE_INFO());
                Assert::IsTrue(changed != given(), L"changed.ior += One<Float>();", LINE_INFO());
            }
        }

        TEST_METHOD(differsByAbsorption)
        {
            {
                auto changed = given();
                changed.absorption[0] += One<Float>();
                Assert::IsFalse(changed == given(), L"changed.absorption[0] += One<Float>();", LINE_INFO());
                Assert::IsTrue(changed != given(), L"changed.absorption[0] += One<Float>();", LINE_INFO());
            }
            {
                auto changed = given();
                changed.absorption[1] += One<Float>();
                Assert::IsFalse(changed == given(), L"changed.absorption[1] += One<Float>();", LINE_INFO());
                Assert::IsTrue(changed != given(), L"changed.absorption[1] += One<Float>();", LINE_INFO());
            }
            {
                auto changed = given();
                changed.absorption[2] += One<Float>();
                Assert::IsFalse(changed == given(), L"changed.absorption[2] += One<Float>();", LINE_INFO());
                Assert::IsTrue(changed != given(), L"changed.absorption[2] += One<Float>();", LINE_INFO());
            }
        }

        TEST_METHOD(differsByScattering)
        {
            for (auto component = 0; component < 3; ++component)
            {
                auto changed = given();
                changed.scattering[component] += One<Float>();
                Assert::IsFalse(changed == given(), L"changed.scattering[component] += One<Float>();", LINE_INFO());
                Assert::IsTrue(changed != given(), L"changed.scattering[component] += One<Float>();", LINE_INFO());
            }
        }

        TEST_METHOD(differsByChannels)
        {
            {
                auto changed = given();
                changed.channelOverride(MaterialChannel::Roughness).reset();
                Assert::IsFalse(changed == given(), L"override removed", LINE_INFO());
                Assert::IsTrue(changed != given(), L"override removed", LINE_INFO());
            }
            {
                auto changed = given();
                changed.channelOverride(MaterialChannel::Roughness) = ChannelModel::image("marble");
                Assert::IsFalse(changed == given(), L"override changed", LINE_INFO());
                Assert::IsTrue(changed != given(), L"override changed", LINE_INFO());
            }
            {
                auto changed = given();
                changed.channelOverride(MaterialChannel::Emittance) = ChannelModel::normals();
                Assert::IsFalse(changed == given(), L"override added", LINE_INFO());
                Assert::IsTrue(changed != given(), L"override added", LINE_INFO());
            }
        }

        TEST_METHOD(overridesReplaceTheTypesChannel)
        {
            MaterialModel material;
            material.channelOverride(MaterialChannel::Diffusion) = ChannelModel::image("checker");
            Assert::IsTrue(material.effectiveChannel(MaterialChannel::Diffusion).kind == ChannelKind::Texture,
                           L"override", LINE_INFO());
            Assert::IsTrue(material.typeChannel(MaterialChannel::Diffusion).kind == ChannelKind::Constant,
                           L"the type's channel stays", LINE_INFO());
        }
    };
}
