#include "raytracing_tests.h"

#include <raytracing/scene/SceneObject.h>

namespace raytracer::test
{
    namespace
    {
        const auto Tolerance = static_cast<Float>(1e-6);

        // One texel of the red 0.25, green 0.5 and blue 0.75
        Float4 texel()
        {
            return Float4{static_cast<Float>(0.25), Half<Float>(), static_cast<Float>(0.75), One<Float>()};
        }

        Float4 sampleChannel(const HDRImage& image, const ImageChannel channel, const Float4& texCoords = Zero<Float4>())
        {
            const HDRImageChannelShader shader{image, channel};
            const SceneObject object{"test"};
            FacetIntersection intersection{};
            intersection.texCoords = texCoords;
            return shader.sample(object, intersection);
        }

        void assertGrey(const Float4& actual, const double expected, const wchar_t* const what)
        {
            const auto value = static_cast<Float>(expected);
            Assert::AreEqual(value, x(actual), Tolerance, what, LINE_INFO());
            Assert::AreEqual(value, y(actual), Tolerance, what, LINE_INFO());
            Assert::AreEqual(value, z(actual), Tolerance, what, LINE_INFO());
            Assert::AreEqual(Zero<Float>(), w(actual), L"w 0", LINE_INFO());
        }

        // Rec. 709's weights of the texel's 0.25, 0.5 and 0.75
        constexpr auto Luminance = 0.2126 * 0.25 + 0.7152 * 0.5 + 0.0722 * 0.75;
    }

    TEST_CLASS(HDRImageChannelShaderTest)
    {
    public:
        TEST_METHOD(givesOneChannelAsGrey)
        {
            HDRImage image{Size2{1, 1}};
            image[0] = texel();
            assertGrey(sampleChannel(image, ImageChannel::Red), 0.25, L"red");
            assertGrey(sampleChannel(image, ImageChannel::Green), 0.5, L"green");
            assertGrey(sampleChannel(image, ImageChannel::Blue), 0.75, L"blue");
        }

        TEST_METHOD(givesTheLuminanceByRec709sWeights)
        {
            HDRImage image{Size2{1, 1}};
            image[0] = texel();
            assertGrey(sampleChannel(image, ImageChannel::Luminance), Luminance, L"the luminance");

            // each primary alone has its weight
            HDRImage primaries{Size2{3, 1}};
            primaries[0] = OneX<Float4>();
            primaries[1] = OneY<Float4>();
            primaries[2] = OneZ<Float4>();
            const auto center = [](const int texel)
            {
                return Float4(static_cast<Float>((texel + 0.5) / 3.0), Half<Float>(), Zero<Float>(), Zero<Float>());
            };
            assertGrey(sampleChannel(primaries, ImageChannel::Luminance, center(0)), 0.2126, L"red's weight");
            assertGrey(sampleChannel(primaries, ImageChannel::Luminance, center(1)), 0.7152, L"green's weight");
            assertGrey(sampleChannel(primaries, ImageChannel::Luminance, center(2)), 0.0722, L"blue's weight");
        }

        TEST_METHOD(allAndAlphaCountAsTheLuminance)
        {
            HDRImage image{Size2{1, 1}};
            image[0] = texel();
            assertGrey(sampleChannel(image, ImageChannel::All), Luminance, L"all");
            assertGrey(sampleChannel(image, ImageChannel::Alpha), Luminance, L"the alpha an image doesn't have");
        }

        TEST_METHOD(samplesBetweenTheTexelsAtTheTextureCoordinates)
        {
            // two texels side by side: green 0.2 and 1
            HDRImage image{Size2{2, 1}};
            image[0] = Float4{One<Float>(), static_cast<Float>(0.2), Zero<Float>(), One<Float>()};
            image[1] = Float4{Zero<Float>(), One<Float>(), One<Float>(), One<Float>()};
            const auto u = [](const double value)
            {
                return Float4(static_cast<Float>(value), Half<Float>(), Zero<Float>(), Zero<Float>());
            };
            assertGrey(sampleChannel(image, ImageChannel::Green, u(0.25)), 0.2, L"the left texel");
            assertGrey(sampleChannel(image, ImageChannel::Green, u(0.75)), 1, L"the right texel");
            assertGrey(sampleChannel(image, ImageChannel::Green, u(0.5)), 0.6, L"between them");
            assertGrey(sampleChannel(image, ImageChannel::Red, u(0.5)), 0.5, L"another channel of the same place");
        }

        TEST_METHOD(keepsValuesBeyondOne)
        {
            HDRImage image{Size2{1, 1}};
            image[0] = Float4{static_cast<Float>(4.5), static_cast<Float>(-0.25), static_cast<Float>(100), One<Float>()};
            assertGrey(sampleChannel(image, ImageChannel::Red), 4.5, L"above 1");
            assertGrey(sampleChannel(image, ImageChannel::Green), -0.25, L"below 0");
            Assert::AreEqual(
                static_cast<Float>(100), x(sampleChannel(image, ImageChannel::Blue)), static_cast<Float>(1e-4),
                L"far above 1", LINE_INFO()
            );
        }

        TEST_METHOD(passesItsWrapToTheImage)
        {
            // the bottom row black, the top row white: at v = 1 Repeat blends both rows, ClampV reads the top row
            HDRImage image{Size2{1, 2}};
            image[0] = OneW<Float4>();
            image[1] = One<Float4>();
            const HDRImageChannelShader repeating{image, ImageChannel::Green};
            const HDRImageChannelShader clamping{image, ImageChannel::Green, TextureWrap::ClampV};
            const SceneObject object{"test"};
            FacetIntersection intersection{};
            intersection.texCoords = Float4{Half<Float>(), One<Float>(), Zero<Float>(), One<Float>()};
            Assert::AreEqual(Half<Float>(), x(repeating.sample(object, intersection)), Tolerance, L"Repeat", LINE_INFO());
            Assert::AreEqual(One<Float>(), x(clamping.sample(object, intersection)), Tolerance, L"ClampV", LINE_INFO());
        }
    };
}
