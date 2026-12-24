#include "raytracing_tests.h"
#include "raytracing/shading/color/view_transform.h"

namespace raytracer::test
{
    using namespace raytracer::color;

    TEST_CLASS(ViewTransformTest)
    {
    public:
        TEST_METHOD(srgbEncodeDecodeRoundTrip)
        {
            const auto linear = Float4{Half<Float>(), static_cast<Float>(0.1), static_cast<Float>(0.9), Zero<Float>()};
            const auto encoded = srgbEncode(linear);
            const auto decoded = srgbDecode(encoded);

            Assert::AreEqual(x(linear), x(decoded), static_cast<Float>(1e-6), L"R round-trip", LINE_INFO());
            Assert::AreEqual(y(linear), y(decoded), static_cast<Float>(1e-6), L"G round-trip", LINE_INFO());
            Assert::AreEqual(z(linear), z(decoded), static_cast<Float>(1e-6), L"B round-trip", LINE_INFO());
        }

        TEST_METHOD(srgbEncodeBlackIsBlack)
        {
            const auto black = Zero<Float4>();
            const auto encoded = srgbEncode(black);

            Assert::AreEqual(Zero<Float>(), x(encoded), static_cast<Float>(1e-7), L"black stays black", LINE_INFO());
        }

        TEST_METHOD(srgbEncodeWhiteIsWhite)
        {
            const auto white = zeroW(One<Float4>());
            const auto encoded = srgbEncode(white);

            Assert::AreEqual(One<Float>(), x(encoded), static_cast<Float>(1e-5), L"white stays white", LINE_INFO());
            Assert::AreEqual(One<Float>(), y(encoded), static_cast<Float>(1e-5), L"white stays white", LINE_INFO());
            Assert::AreEqual(One<Float>(), z(encoded), static_cast<Float>(1e-5), L"white stays white", LINE_INFO());
        }

        TEST_METHOD(srgbEncodedValueHigherThanLinear)
        {
            const auto linear = zeroW(Half<Float4>());
            const auto encoded = srgbEncode(linear);

            Assert::IsTrue(x(encoded) > Half<Float>(), L"sRGB encode raises mid-tones", LINE_INFO());
        }

        TEST_METHOD(srgbLinearSegmentBelowThreshold)
        {
            const auto linear = zeroW(Float4(static_cast<Float>(0.002)));
            const auto encoded = srgbEncode(linear);

            Assert::AreEqual(
                static_cast<Float>(0.002 * 12.92), x(encoded), static_cast<Float>(1e-6),
                L"linear segment", LINE_INFO()
            );
        }

        TEST_METHOD(srgbDecodeLinearSegment)
        {
            const auto encoded = zeroW(Float4(static_cast<Float>(0.04)));
            const auto decoded = srgbDecode(encoded);

            Assert::AreEqual(
                static_cast<Float>(0.04 / 12.92), x(decoded), static_cast<Float>(1e-6), L"decode linear segment",
                LINE_INFO()
            );
        }

        TEST_METHOD(srgbWComponentPreserved)
        {
            const auto v = Float4{Half<Float>(), Half<Float>(), Half<Float>(), static_cast<Float>(42)};
            const auto encoded = srgbEncode(v);

            Assert::AreEqual(
                static_cast<Float>(42), w(encoded), static_cast<Float>(1e-7), L"W preserved on encode", LINE_INFO()
            );

            const auto decoded = srgbDecode(encoded);
            Assert::AreEqual(
                static_cast<Float>(42), w(decoded), static_cast<Float>(1e-7), L"W preserved on decode", LINE_INFO()
            );
        }

        TEST_METHOD(acesFilmicBlackIsBlack)
        {
            const auto black = Zero<Float4>();
            const auto mapped = acesFilmic(black);

            Assert::AreEqual(Zero<Float>(), x(mapped), static_cast<Float>(1e-5), L"black maps to ~black", LINE_INFO());
        }

        TEST_METHOD(acesFilmicOutputInUnitRange)
        {
            const auto bright = Float4{static_cast<Float>(10), static_cast<Float>(5), Two<Float>(), Zero<Float>()};
            const auto mapped = acesFilmic(bright);

            Assert::IsTrue(x(mapped) >= Zero<Float>() && x(mapped) <= One<Float>(), L"R in [0,1]", LINE_INFO());
            Assert::IsTrue(y(mapped) >= Zero<Float>() && y(mapped) <= One<Float>(), L"G in [0,1]", LINE_INFO());
            Assert::IsTrue(z(mapped) >= Zero<Float>() && z(mapped) <= One<Float>(), L"B in [0,1]", LINE_INFO());
        }

        TEST_METHOD(acesFilmicMonotone)
        {
            const auto low = zeroW(Float4(static_cast<Float>(0.1)));
            const auto mid = zeroW(One<Float4>());
            const auto high = zeroW(Float4(static_cast<Float>(5)));

            const auto mLow = acesFilmic(low);
            const auto mMid = acesFilmic(mid);
            const auto mHigh = acesFilmic(high);

            Assert::IsTrue(x(mLow) < x(mMid), L"monotone low < mid", LINE_INFO());
            Assert::IsTrue(x(mMid) < x(mHigh), L"monotone mid < high", LINE_INFO());
        }

        TEST_METHOD(acesFilmicClampsNegativeInput)
        {
            const auto negative = Float4{NegativeOne<Float>(), -Half<Float>(), NegativeTwo<Float>(), Zero<Float>()};
            const auto mapped = acesFilmic(negative);

            Assert::IsTrue(x(mapped) >= Zero<Float>(), L"negative clamped", LINE_INFO());
        }

        TEST_METHOD(agxDarkerInputMapsLower)
        {
            const auto dark = zeroW(Float4(static_cast<Float>(0.001)));
            const auto mid = zeroW(Half<Float4>());
            const auto mappedDark = agx(dark);
            const auto mappedMid = agx(mid);

            Assert::IsTrue(x(mappedDark) < x(mappedMid), L"darker input maps lower", LINE_INFO());
        }

        TEST_METHOD(agxOutputInUnitRange)
        {
            const auto bright = Float4{static_cast<Float>(10), static_cast<Float>(5), Two<Float>(), Zero<Float>()};
            const auto mapped = agx(bright);

            Assert::IsTrue(x(mapped) >= Zero<Float>() && x(mapped) <= One<Float>(), L"R in [0,1]", LINE_INFO());
            Assert::IsTrue(y(mapped) >= Zero<Float>() && y(mapped) <= One<Float>(), L"G in [0,1]", LINE_INFO());
            Assert::IsTrue(z(mapped) >= Zero<Float>() && z(mapped) <= One<Float>(), L"B in [0,1]", LINE_INFO());
        }

        // A row's colours are the single ones' bit for bit: pairs below white (the shortcut), above it, mixed, at
        // white itself, no numbers, and the last of an odd count
        TEST_METHOD(agxOfARowIsEachColoursOwn)
        {
            const auto nan = std::numeric_limits<Float>::quiet_NaN();
            alignas(YMM_ALIGNMENT) const Float4 colours[] = {
                Float4(static_cast<Float>(0.2), static_cast<Float>(0.5), static_cast<Float>(0.9), Zero<Float>()),
                Float4(static_cast<Float>(0.7), static_cast<Float>(0.01), Zero<Float>(), Zero<Float>()),
                Float4(static_cast<Float>(3), static_cast<Float>(0.5), static_cast<Float>(0.1), Zero<Float>()),
                Float4(static_cast<Float>(40), static_cast<Float>(50), static_cast<Float>(60), Zero<Float>()),
                Float4(static_cast<Float>(0.3), static_cast<Float>(0.3), static_cast<Float>(0.3), Zero<Float>()),
                Float4(static_cast<Float>(0.3), static_cast<Float>(1.5), static_cast<Float>(0.3), Zero<Float>()),
                One<Float4>(),
                Float4(std::nextafter(One<Float>(), Zero<Float>())),
                Float4(nan, static_cast<Float>(0.5), static_cast<Float>(0.5), Zero<Float>()),
                Float4(static_cast<Float>(-0.5), static_cast<Float>(0.5), static_cast<Float>(0.5), Zero<Float>()),
                Float4(static_cast<Float>(0.4), static_cast<Float>(0.4), static_cast<Float>(0.1), Zero<Float>()),
            };
            constexpr auto Count = std::size(colours);
            for (const auto stops : {Zero<Float>(), Two<Float>(), static_cast<Float>(-3)})
            {
                const auto scale = Float4(std::exp2(stops));
                alignas(YMM_ALIGNMENT) Float4 row[Count];
                agx(colours, row, Count, scale);
                for (auto i = Zero<ASizeT>(); i < Count; ++i)
                {
                    const auto single = agx(colours[i] * scale);
                    Assert::IsTrue(std::memcmp(&single, &row[i], sizeof(single)) == 0, L"bit for bit", LINE_INFO());
                }
            }
        }

        TEST_METHOD(agxMonotone)
        {
            const auto low = zeroW(Float4(static_cast<Float>(0.1)));
            const auto mid = zeroW(One<Float4>());
            const auto high = zeroW(Float4(static_cast<Float>(5)));

            const auto mLow = agx(low);
            const auto mMid = agx(mid);
            const auto mHigh = agx(high);

            Assert::IsTrue(x(mLow) < x(mMid), L"monotone low < mid", LINE_INFO());
            Assert::IsTrue(x(mMid) < x(mHigh), L"monotone mid < high", LINE_INFO());
        }

        TEST_METHOD(agxPreservesKeyGray)
        {
            const auto keyGray = zeroW(Float4(static_cast<Float>(0.18)));
            const auto mapped = agx(keyGray);

            Assert::AreEqual(
                x(mapped), y(mapped), static_cast<Float>(1e-4), L"achromatic input stays achromatic", LINE_INFO()
            );
            Assert::AreEqual(
                Half<Float>(), x(mapped), static_cast<Float>(0.1), L"key gray maps near perceptual mid-gray",
                LINE_INFO()
            );
        }

        TEST_METHOD(agxWhiteIsNearWhite)
        {
            const auto white = zeroW(One<Float4>());
            const auto mapped = agx(white);

            Assert::IsTrue(x(mapped) > static_cast<Float>(0.4), L"white maps above mid", LINE_INFO());
            Assert::IsTrue(y(mapped) > static_cast<Float>(0.4), L"white maps above mid", LINE_INFO());
            Assert::IsTrue(z(mapped) > static_cast<Float>(0.4), L"white maps above mid", LINE_INFO());
        }

        TEST_METHOD(agxShowsBrightColorsTintedAndVeryBrightOnesWhite)
        {
            const auto weights = Float4(
                static_cast<Float>(0.2126), static_cast<Float>(0.7152), static_cast<Float>(0.0722), Zero<Float>()
            );
            const auto least = [](const Float4 &mapped) noexcept
            {
                return std::min({x(mapped), y(mapped), z(mapped)});
            };
            const auto most = [](const Float4 &mapped) noexcept
            {
                return std::max({x(mapped), y(mapped), z(mapped)});
            };
            // a light's surface of 8 times display white's luminance: a tint of its color; of 128 times: white
            for (const auto &color : {OneX<Float4>(), OneY<Float4>(), OneZ<Float4>()})
            {
                const auto luminance = dot3(color, weights);
                const auto bright = agx(color * (static_cast<Float>(8) / luminance));
                const auto between = agx(color * (static_cast<Float>(32) / luminance));
                const auto veryBright = agx(color * (static_cast<Float>(128) / luminance));

                Assert::IsTrue(most(bright) > static_cast<Float>(0.95), L"bright", LINE_INFO());
                Assert::IsTrue(least(bright) < static_cast<Float>(0.8), L"tinted", LINE_INFO());
                Assert::IsTrue(least(bright) > static_cast<Float>(0.3), L"pale", LINE_INFO());
                Assert::IsTrue(least(between) > least(bright), L"paler with the brightness", LINE_INFO());
                Assert::IsTrue(least(veryBright) > static_cast<Float>(0.95), L"white", LINE_INFO());
            }
        }

        TEST_METHOD(agxKeepsTheOrderOfABrightColorsChannels)
        {
            const auto orange = agx(Float4(static_cast<Float>(8), Two<Float>(), Zero<Float>(), Zero<Float>()));
            Assert::IsTrue(x(orange) > y(orange) && y(orange) > z(orange), L"orange", LINE_INFO());
        }

        TEST_METHOD(agxKeepsBrightGreys)
        {
            const auto grey = agx(zeroW(Float4(static_cast<Float>(50))));
            Assert::AreEqual(x(grey), y(grey), static_cast<Float>(1e-3), L"grey", LINE_INFO());
            Assert::IsTrue(x(grey) > static_cast<Float>(0.95), L"grey: white", LINE_INFO());
        }
    };
}
