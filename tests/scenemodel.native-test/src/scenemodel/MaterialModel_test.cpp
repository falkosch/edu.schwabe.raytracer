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
            material.color = Color::grey(0.5f);
            material.specular = 0.04f;
            material.roughness = 0.3f;

            material.type = MaterialType::Matte;
            Assert::AreEqual(0.5f, value(material.effectiveChannel(MaterialChannel::Diffusion)), L"matte diffusion",
                             LINE_INFO());
            Assert::AreEqual(0.f, value(material.effectiveChannel(MaterialChannel::Reflectance)), L"matte lobe off",
                             LINE_INFO());
            Assert::AreEqual(1.f, value(material.effectiveChannel(MaterialChannel::Roughness)), L"matte roughness",
                             LINE_INFO());

            material.type = MaterialType::Plastic;
            Assert::AreEqual(0.04f, value(material.effectiveChannel(MaterialChannel::Specular)), L"plastic F0",
                             LINE_INFO());
            Assert::AreEqual(0.3f, value(material.effectiveChannel(MaterialChannel::Roughness)), L"plastic roughness",
                             LINE_INFO());

            material.type = MaterialType::Metal;
            Assert::AreEqual(0.f, value(material.effectiveChannel(MaterialChannel::Diffusion)), L"no diffusion",
                             LINE_INFO());
            Assert::AreEqual(0.5f, value(material.effectiveChannel(MaterialChannel::Specular)), L"metal F0", LINE_INFO());

            material.type = MaterialType::Dielectric;
            material.ior = 1.5f;
            material.absorption = Float3(1.f, 2.f, 3.f);
            Assert::AreEqual(0.04f, value(material.effectiveChannel(MaterialChannel::Specular)), 1e-6f,
                             L"F0 of glass", LINE_INFO());
            Assert::AreEqual(3.f, material.effectiveChannel(MaterialChannel::Transmittance).color.values[2],
                             L"absorption lengths", LINE_INFO());

            material.type = MaterialType::Emissive;
            Assert::AreEqual(0.5f, value(material.effectiveChannel(MaterialChannel::Emittance)), L"emittance",
                             LINE_INFO());
            Assert::AreEqual(0.f, value(material.effectiveChannel(MaterialChannel::Diffusion)), L"no diffusion",
                             LINE_INFO());
        }

        static MaterialModel given()
        {
            MaterialModel material;
            material.type = MaterialType::Dielectric;
            material.color = Color::linearSRGB(0.2f, 0.4f, 0.6f);
            material.specular = 0.05f;
            material.roughness = 0.3f;
            material.ior = 1.5f;
            material.absorption = Float3(1.f, 2.f, 3.f);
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
                changed.color = Color::grey(0.5f);
                Assert::IsFalse(changed == given(), L"changed.color = Color::grey(0.5f);", LINE_INFO());
                Assert::IsTrue(changed != given(), L"changed.color = Color::grey(0.5f);", LINE_INFO());
            }
        }

        TEST_METHOD(differsBySpecular)
        {
            {
                auto changed = given();
                changed.specular += 1.f;
                Assert::IsFalse(changed == given(), L"changed.specular += 1.f;", LINE_INFO());
                Assert::IsTrue(changed != given(), L"changed.specular += 1.f;", LINE_INFO());
            }
        }

        TEST_METHOD(differsByRoughness)
        {
            {
                auto changed = given();
                changed.roughness += 1.f;
                Assert::IsFalse(changed == given(), L"changed.roughness += 1.f;", LINE_INFO());
                Assert::IsTrue(changed != given(), L"changed.roughness += 1.f;", LINE_INFO());
            }
        }

        TEST_METHOD(differsByIor)
        {
            {
                auto changed = given();
                changed.ior += 1.f;
                Assert::IsFalse(changed == given(), L"changed.ior += 1.f;", LINE_INFO());
                Assert::IsTrue(changed != given(), L"changed.ior += 1.f;", LINE_INFO());
            }
        }

        TEST_METHOD(differsByAbsorption)
        {
            {
                auto changed = given();
                changed.absorption[0] += 1.f;
                Assert::IsFalse(changed == given(), L"changed.absorption[0] += 1.f;", LINE_INFO());
                Assert::IsTrue(changed != given(), L"changed.absorption[0] += 1.f;", LINE_INFO());
            }
            {
                auto changed = given();
                changed.absorption[1] += 1.f;
                Assert::IsFalse(changed == given(), L"changed.absorption[1] += 1.f;", LINE_INFO());
                Assert::IsTrue(changed != given(), L"changed.absorption[1] += 1.f;", LINE_INFO());
            }
            {
                auto changed = given();
                changed.absorption[2] += 1.f;
                Assert::IsFalse(changed == given(), L"changed.absorption[2] += 1.f;", LINE_INFO());
                Assert::IsTrue(changed != given(), L"changed.absorption[2] += 1.f;", LINE_INFO());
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
