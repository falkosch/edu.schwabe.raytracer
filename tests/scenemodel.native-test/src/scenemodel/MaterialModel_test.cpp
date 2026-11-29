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
            material.absorption = {1.f, 2.f, 3.f};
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
