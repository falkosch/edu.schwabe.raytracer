#include "raytracing_tests.h"

#include <limits>
#include <utility>
#include <vector>

namespace raytracer::test
{
    namespace
    {
        Float4 at(const double u, const double v = 0.5)
        {
            return Float4(static_cast<Float>(u), static_cast<Float>(v), Zero<Float>(), Zero<Float>());
        }

        // Two texels side by side: the left one cut out, the right one there
        CutoutMask leftCutOut()
        {
            return CutoutMask(2, 1, {UInt_8{0}, UInt_8{255}});
        }

        // Two texels side by side (blue, green, red, alpha each): a transparent green, an opaque magenta
        const std::vector<unsigned char> GreenAndMagenta{0, 255, 0, 0, 255, 0, 255, 255};
    }

    TEST_CLASS(CutoutMaskTest)
    {
    public:
        TEST_METHOD(coversWhereItsTexelsAreOpaque)
        {
            const auto mask = leftCutOut();
            Assert::IsFalse(mask.covers(at(0.25)), L"the left texel's center", LINE_INFO());
            Assert::IsTrue(mask.covers(at(0.75)), L"the right texel's center", LINE_INFO());
            Assert::IsFalse(mask.covers(at(0.25, 0.1)), L"whatever v of its one row", LINE_INFO());
            Assert::IsTrue(mask.covers(at(0.75, 0.9)), L"whatever v of its one row", LINE_INFO());
        }

        TEST_METHOD(betweenTexelsTheOpacityBetweenThemCounts)
        {
            const auto mask = leftCutOut();
            // from u = 0.25 to 0.75 the opacity grows from 0 to 1: the threshold of a half lies at 0.5
            Assert::IsFalse(mask.covers(at(0.45)), L"below a half", LINE_INFO());
            Assert::IsTrue(mask.covers(at(0.55)), L"above a half", LINE_INFO());
            Assert::IsTrue(mask.covers(at(0.5)), L"at the threshold it is there", LINE_INFO());
        }

        TEST_METHOD(repeats)
        {
            const auto mask = leftCutOut();
            Assert::IsFalse(mask.covers(at(1.25)), L"the left texel a period on", LINE_INFO());
            Assert::IsTrue(mask.covers(at(1.75)), L"the right texel a period on", LINE_INFO());
            Assert::IsTrue(mask.covers(at(-0.25)), L"the right texel a period back", LINE_INFO());
            Assert::IsFalse(mask.covers(at(-0.75, -3.5)), L"the left texel a period back", LINE_INFO());
            // across the edge the right texel fades into the left one: the threshold lies at u = 0 and 1
            Assert::IsFalse(mask.covers(at(0.05)), L"right after the edge", LINE_INFO());
            Assert::IsTrue(mask.covers(at(0.95)), L"right before the edge", LINE_INFO());
        }

        TEST_METHOD(rowsCountFromTheBottom)
        {
            // one column: the bottom row there, the top row cut out
            const CutoutMask mask(1, 2, {UInt_8{255}, UInt_8{0}});
            Assert::IsTrue(mask.covers(at(0.5, 0.25)), L"the bottom row", LINE_INFO());
            Assert::IsFalse(mask.covers(at(0.5, 0.75)), L"the top row", LINE_INFO());
        }

        TEST_METHOD(theThresholdIsTheOpacityFromWhichItCovers)
        {
            const std::vector<UInt_8> opacities{UInt_8{100}, UInt_8{200}};
            const CutoutMask low(2, 1, opacities, static_cast<Float>(0.3));
            Assert::IsTrue(low.covers(at(0.25)) && low.covers(at(0.75)), L"both above 0.3", LINE_INFO());
            Assert::IsFalse(low.cutsAnything(), L"cuts nothing out", LINE_INFO());

            const CutoutMask half(2, 1, opacities);
            Assert::AreEqual(Half<Float>(), CutoutMask::DefaultThreshold, L"a half by default", LINE_INFO());
            Assert::IsFalse(half.covers(at(0.25)), L"100 of 255 is below a half", LINE_INFO());
            Assert::IsTrue(half.covers(at(0.75)), L"200 of 255 is above", LINE_INFO());
            Assert::IsTrue(half.cutsAnything(), L"cuts the left texel out", LINE_INFO());

            const CutoutMask high(2, 1, opacities, static_cast<Float>(0.9));
            Assert::IsFalse(high.covers(at(0.25)) || high.covers(at(0.75)), L"both below 0.9", LINE_INFO());
            Assert::IsTrue(high.cutsAnything(), L"cuts everything out", LINE_INFO());
        }

        TEST_METHOD(coordinatesThatAreNoNumbersCover)
        {
            const auto nan = std::numeric_limits<Float>::quiet_NaN();
            Assert::IsTrue(leftCutOut().covers(Float4(nan)), L"no number: there", LINE_INFO());
            // also where no texel is there
            const CutoutMask nothing(2, 2, std::vector<UInt_8>(4, UInt_8{0}));
            Assert::IsFalse(nothing.covers(at(0.3, 0.6)), L"cut out everywhere", LINE_INFO());
            Assert::IsTrue(nothing.covers(Float4(nan)), L"but for no number", LINE_INFO());
            Assert::IsTrue(
                nothing.covers(Float4(nan, Half<Float>(), Zero<Float>(), Zero<Float>())), L"u no number", LINE_INFO()
            );
            Assert::IsTrue(
                nothing.covers(Float4(Half<Float>(), nan, Zero<Float>(), Zero<Float>())), L"v no number", LINE_INFO()
            );
        }

        TEST_METHOD(cutsAnythingTellsWhetherATexelLiesBelowTheThreshold)
        {
            Assert::IsTrue(leftCutOut().cutsAnything(), L"one texel cut out", LINE_INFO());
            Assert::IsFalse(
                CutoutMask(2, 1, {UInt_8{255}, UInt_8{128}}).cutsAnything(), L"128 of 255 is above a half",
                LINE_INFO()
            );
            Assert::IsTrue(
                CutoutMask(2, 1, {UInt_8{255}, UInt_8{127}}).cutsAnything(), L"127 of 255 is below", LINE_INFO()
            );
        }

        TEST_METHOD(ofImageTakesTheChannel)
        {
            const auto covers = [](const ImageChannel channel)
            {
                const auto mask = CutoutMask::ofImage(2, 1, GreenAndMagenta, channel);
                return std::pair{mask.covers(at(0.25)), mask.covers(at(0.75))};
            };
            Assert::IsTrue(covers(ImageChannel::Red) == std::pair{false, true}, L"red: the magenta", LINE_INFO());
            Assert::IsTrue(covers(ImageChannel::Green) == std::pair{true, false}, L"green: the green", LINE_INFO());
            Assert::IsTrue(covers(ImageChannel::Blue) == std::pair{false, true}, L"blue: the magenta", LINE_INFO());
            Assert::IsTrue(covers(ImageChannel::Alpha) == std::pair{false, true}, L"alpha: the opaque", LINE_INFO());
            // green weighs 0.7152, red and blue together 0.2848
            Assert::IsTrue(
                covers(ImageChannel::Luminance) == std::pair{true, false}, L"luminance: the green", LINE_INFO()
            );
        }

        TEST_METHOD(ofImageTakesTheAlphaWhereTheImageHasOneElseTheLuminance)
        {
            const auto withAlpha = CutoutMask::ofImage(2, 1, GreenAndMagenta, ImageChannel::All);
            Assert::IsFalse(withAlpha.covers(at(0.25)), L"the transparent texel", LINE_INFO());
            Assert::IsTrue(withAlpha.covers(at(0.75)), L"the opaque texel", LINE_INFO());
            Assert::IsTrue(withAlpha.cutsAnything(), L"cuts", LINE_INFO());

            // the same colours, opaque everywhere
            auto opaque = GreenAndMagenta;
            opaque[3] = 255;
            const auto byLuminance = CutoutMask::ofImage(2, 1, opaque, ImageChannel::All);
            Assert::IsTrue(byLuminance.covers(at(0.25)), L"the bright green", LINE_INFO());
            Assert::IsFalse(byLuminance.covers(at(0.75)), L"the dark magenta", LINE_INFO());

            // one texel of an alpha just below 255 makes it the alpha's
            opaque[3] = 254;
            const auto nearlyOpaque = CutoutMask::ofImage(2, 1, opaque, ImageChannel::All);
            Assert::IsTrue(nearlyOpaque.covers(at(0.25)) && nearlyOpaque.covers(at(0.75)), L"by alpha", LINE_INFO());
            Assert::IsFalse(nearlyOpaque.cutsAnything(), L"which cuts nothing", LINE_INFO());
        }

        TEST_METHOD(ofImageKeepsWhiteOpaqueAndBlackCutOut)
        {
            const std::vector<unsigned char> blackAndWhite{0, 0, 0, 255, 255, 255, 255, 255};
            const auto mask = CutoutMask::ofImage(2, 1, blackAndWhite, ImageChannel::Luminance);
            Assert::IsFalse(mask.covers(at(0.25)), L"black", LINE_INFO());
            Assert::IsTrue(mask.covers(at(0.75)), L"white", LINE_INFO());
            // white is fully opaque: nothing of it is lost between the texels of a white image
            const std::vector<unsigned char> white(8, 255);
            Assert::IsFalse(
                CutoutMask::ofImage(2, 1, white, ImageChannel::Luminance, static_cast<Float>(0.999)).cutsAnything(),
                L"white stays above any threshold below 1", LINE_INFO()
            );
            // the threshold is passed on
            Assert::IsFalse(
                CutoutMask::ofImage(2, 1, GreenAndMagenta, ImageChannel::Luminance, static_cast<Float>(0.2))
                    .cutsAnything(),
                L"both above 0.2", LINE_INFO()
            );
        }
    };
}
