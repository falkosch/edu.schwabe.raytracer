#include "scenemodel_tests.h"

namespace scenemodel::test
{
    TEST_CLASS (ChannelModelTest)
    {
        // An image channel away from the defaults
        static ChannelModel given()
        {
            auto channel = ChannelModel::image("orm");
            channel.linear = true;
            channel.imageChannel = raytracer::ImageChannel::Green;
            channel.wrap = raytracer::TextureWrap::ClampV;
            return channel;
        }

        public
        :
        TEST_METHOD(equalsItsCopy)
        {
            const auto channel = given();
            const auto copy = channel;
            Assert::IsTrue(channel == copy, L"equal", LINE_INFO());
            Assert::IsFalse(channel != copy, L"not unequal", LINE_INFO());
        }

        TEST_METHOD(anImageIsItsColourByDefault)
        {
            const auto channel = ChannelModel::image("marble");
            Assert::IsTrue(channel.kind == ChannelKind::Texture, L"a texture", LINE_INFO());
            Assert::AreEqual(std::string("marble"), channel.texture, L"its image", LINE_INFO());
            Assert::IsTrue(channel.imageChannel == raytracer::ImageChannel::All, L"all channels", LINE_INFO());
            Assert::IsFalse(channel.linear, L"decoded from sRGB", LINE_INFO());
            Assert::IsTrue(channel.wrap == raytracer::TextureWrap::Repeat, L"repeated", LINE_INFO());
            Assert::IsTrue(ChannelModel{}.imageChannel == raytracer::ImageChannel::All, L"the default", LINE_INFO());
        }

        TEST_METHOD(differsByImageChannel)
        {
            for (const auto imageChannel : {raytracer::ImageChannel::All, raytracer::ImageChannel::Red,
                                            raytracer::ImageChannel::Blue})
            {
                auto changed = given();
                changed.imageChannel = imageChannel;
                Assert::IsFalse(changed == given(), L"another channel of the image", LINE_INFO());
                Assert::IsTrue(changed != given(), L"another channel of the image", LINE_INFO());
            }
        }

        TEST_METHOD(differsByTextureLinearAndWrap)
        {
            {
                auto changed = given();
                changed.texture = "marble";
                Assert::IsTrue(changed != given(), L"another image", LINE_INFO());
            }
            {
                auto changed = given();
                changed.linear = false;
                Assert::IsTrue(changed != given(), L"decoded", LINE_INFO());
            }
            {
                auto changed = given();
                changed.wrap = raytracer::TextureWrap::Repeat;
                Assert::IsTrue(changed != given(), L"another wrap", LINE_INFO());
            }
        }

        TEST_METHOD(aProductDiffersByItsFactorsImageChannel)
        {
            const auto product = ChannelModel::product({given(), ChannelModel::constant(Color::grey(Half<Float>()))});
            auto changed = product;
            changed.factors[0].imageChannel = raytracer::ImageChannel::Red;
            Assert::IsTrue(product == ChannelModel{product}, L"equals its copy", LINE_INFO());
            Assert::IsTrue(changed != product, L"a factor's channel", LINE_INFO());
        }
    };
}
