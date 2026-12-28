#include "raytracing_tests.h"

#include <cmath>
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

        TEST_METHOD(coverageWithinTellsWhetherARectangleIsThereAsAWhole)
        {
            // 64 x 64 texels, the left half cut out
            std::vector<UInt_8> opacities;
            for (auto texel = 0; texel < 64 * 64; ++texel)
            {
                opacities.push_back(texel % 64 < 32 ? UInt_8{0} : UInt_8{255});
            }
            const CutoutMask mask(64, 64, opacities);
            Assert::AreEqual(One<Float>(), mask.coverageWithin(at(0.7, 0.3), at(0.8, 0.4)), L"there", LINE_INFO());
            Assert::AreEqual(Zero<Float>(), mask.coverageWithin(at(0.2, 0.3), at(0.3, 0.4)), L"cut out", LINE_INFO());
            const auto across = mask.coverageWithin(at(0.45, 0.3), at(0.55, 0.4));
            Assert::IsTrue(across > Zero<Float>() && across < One<Float>(), L"across the edge", LINE_INFO());
            // a rectangle that only reaches over the edge isn't taken for whole
            const auto reaching = mask.coverageWithin(at(0.49, 0.1), at(0.9, 0.2));
            Assert::IsTrue(reaching < One<Float>(), L"a little of it cut out", LINE_INFO());
            Assert::AreEqual(
                Half<Float>(), mask.coverageWithin(at(0, 0), at(1, 1)), static_cast<Float>(0.01), L"all of the image",
                LINE_INFO()
            );
            Assert::AreEqual(One<Float>(), mask.coverageWithin(at(0.75), at(0.75)), L"a point", LINE_INFO());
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

        TEST_METHOD(coverageWithinATexelFollowsTheEdgesDistance)
        {
            // the opacity grows by 1 per texel (half of u) from u = 0.25 to 0.75: the edge lies at u = 0.5
            const auto mask = leftCutOut();
            // the mask is 2 by 1 texels: a texel is 1 / sqrt(2) of the width that coverage takes
            const auto width = static_cast<Float>(0.4 / std::sqrt(2.0));
            const auto assertCoverage = [&](const double expected, const double u, const wchar_t* const what)
            {
                Assert::AreEqual(
                    static_cast<Float>(expected), mask.coverage(at(u), width), static_cast<Float>(1e-4), what,
                    LINE_INFO()
                );
            };
            assertCoverage(0.5, 0.5, L"half of a ray on the edge");
            assertCoverage(0.75, 0.55, L"0.1 texels beyond it, a quarter of 0.4");
            assertCoverage(0.25, 0.45, L"as far on the other side");
            assertCoverage(1, 0.65, L"whole where the ray misses the edge");
            assertCoverage(0, 0.35, L"nothing on the other side");
            // where the opacity stays the same there is no edge
            assertCoverage(1, 0.75, L"the right texel's center");
            assertCoverage(0, 0.25, L"the left texel's center");
        }

        TEST_METHOD(coverageWithinATexelFollowsEdgesInAnyDirection)
        {
            // the lower left texel is there, the others are cut out; along the diagonal through the texels' middle the
            // edge is crossed at a right angle
            const CutoutMask corner(2, 2, {UInt_8{255}, UInt_8{0}, UInt_8{0}, UInt_8{0}});
            const auto width = static_cast<Float>(0.05);
            auto last = One<Float>();
            auto partly = 0;
            for (auto step = 0; step <= 100; ++step)
            {
                const auto place = 0.25 + 0.5 * step / 100;
                const auto covered = corner.coverage(at(place, place), width);
                Assert::IsTrue(covered <= last, L"falls away from the texel", LINE_INFO());
                Assert::AreEqual(
                    corner.covers(at(place, place)), covered >= Half<Float>(), L"half where the edge lies", LINE_INFO()
                );
                partly += covered > Zero<Float>() && covered < One<Float>() ? 1 : 0;
                last = covered;
            }
            // 0.05 of the width along the edge's normal, 0.035 along either axis: 7 steps of 0.005
            Assert::IsTrue(partly >= 6 && partly <= 8, L"over the ray's width", LINE_INFO());
        }

        TEST_METHOD(coverageOfManyTexelsIsTheirShare)
        {
            // a quarter of the texels is there
            std::vector<UInt_8> opacities(64 * 64, UInt_8{0});
            for (auto row = 0; row < 64; row += 2)
            {
                for (auto column = 0; column < 64; column += 2)
                {
                    opacities[static_cast<size_t>(64 * row + column)] = UInt_8{255};
                }
            }
            const CutoutMask mask(64, 64, opacities);
            const auto quarter = static_cast<Float>(0.25);
            const auto tolerance = static_cast<Float>(1.0 / 255);
            for (const auto texels : {2.0, 3.0, 8.0, 64.0, 1000.0})
            {
                const auto width = static_cast<Float>(texels / 64);
                Assert::AreEqual(quarter, mask.coverage(at(0.37, 0.61), width), tolerance, L"a quarter", LINE_INFO());
            }
            // from one texel to two it goes from the texel's own to the share
            const auto there = at(0.5 / 64, 0.5 / 64);
            Assert::AreEqual(
                One<Float>(), mask.coverage(there, static_cast<Float>(1.0001 / 64)), tolerance, L"the texel",
                LINE_INFO()
            );
            Assert::AreEqual(
                static_cast<Float>(0.625), mask.coverage(there, static_cast<Float>(std::sqrt(2.0) / 64)), tolerance,
                L"halfway", LINE_INFO()
            );
        }

        // The threshold decides each texel before they are averaged: faint texels count as cut out, not as a part
        TEST_METHOD(coverageCountsTheTexelsAboveTheThreshold)
        {
            const std::vector<UInt_8> opacities{UInt_8{100}, UInt_8{100}, UInt_8{100}, UInt_8{200}};
            const CutoutMask half(2, 2, opacities);
            Assert::AreEqual(
                static_cast<Float>(0.25), half.coverage(at(0.3), Two<Float>()), static_cast<Float>(1.0 / 255),
                L"one of four", LINE_INFO()
            );
            const CutoutMask low(2, 2, opacities, static_cast<Float>(0.3));
            Assert::AreEqual(One<Float>(), low.coverage(at(0.3), Two<Float>()), L"all of them", LINE_INFO());
            Assert::IsFalse(low.cutsAnything(), L"whose levels cut nothing either", LINE_INFO());
        }

        TEST_METHOD(coverageOfNoNumbersIsWhole)
        {
            const auto nan = std::numeric_limits<Float>::quiet_NaN();
            const CutoutMask nothing(4, 4, std::vector<UInt_8>(16, UInt_8{0}));
            for (const auto width : {static_cast<Float>(0.01), One<Float>(), static_cast<Float>(100)})
            {
                Assert::AreEqual(One<Float>(), nothing.coverage(Float4(nan), width), L"no number: there", LINE_INFO());
                Assert::AreEqual(Zero<Float>(), nothing.coverage(at(0.3), width), L"cut out", LINE_INFO());
            }
            const auto infinity = std::numeric_limits<Float>::infinity();
            Assert::AreEqual(Zero<Float>(), nothing.coverage(at(0.3), infinity), L"any width", LINE_INFO());
            Assert::AreEqual(Zero<Float>(), nothing.coverage(at(0.3), nan), L"or none", LINE_INFO());
        }
    };
}
