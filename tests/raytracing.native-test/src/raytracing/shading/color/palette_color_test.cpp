#include "raytracing_tests.h"

#include <raytracing/shading/color/palette_color.h>
#include <raytracing/shading/color/rgb_luminance.h>

#include <vectorization.h>

#include <limits>

namespace raytracer::test
{
    using namespace raytracer::color;

    TEST_CLASS (PaletteColorTest)
    {
        public
        :
        static void assertColor(const Float4& expected, const Float4& color, const wchar_t* message)
        {
            for (auto channel = Zero<ASizeT>(); channel < ASizeT{4}; ++channel)
            {
                Assert::AreEqual(expected[channel], color[channel], static_cast<Float>(1e-5), message, LINE_INFO());
            }
        }

        TEST_METHOD(whiteHotIsTheGreyItself)
        {
            for (const auto value : {Zero<Float>(), static_cast<Float>(0.3), static_cast<Float>(0.77), One<Float>()})
            {
                assertColor(oneW(Float4(value)), paletteColor(Palette::WhiteHot, value), L"white hot");
                assertColor(oneW(Float4(One<Float>() - value)), paletteColor(Palette::BlackHot, value), L"black hot");
            }
        }

        // All but the black hot one begin dark and end bright, each colour within the display's
        TEST_METHOD(palettesGoFromDarkToBright)
        {
            for (auto index = 0; index < Palettes; ++index)
            {
                const auto palette = static_cast<Palette>(index);
                const auto dark = rgbLuminance(paletteColor(palette, Zero<Float>()));
                const auto bright = rgbLuminance(paletteColor(palette, One<Float>()));
                Assert::IsTrue(
                    palette == Palette::BlackHot ? dark > bright : dark < static_cast<Float>(0.1) && bright > dark,
                    L"dark to bright", LINE_INFO()
                );
                for (auto step = 0; step <= 100; ++step)
                {
                    const auto color = paletteColor(palette, static_cast<Float>(step) / static_cast<Float>(100));
                    Assert::IsTrue(
                        allTrue(color >= Zero<Float4>()) && allTrue(color <= One<Float4>()), L"within", LINE_INFO()
                    );
                }
            }
        }

        // P43's green (x 0.334, y 0.561): brightest in green, some red, hardly blue; P45 a bluish white
        TEST_METHOD(phosphorsKeepTheirHue)
        {
            for (const auto value : {static_cast<Float>(0.2), One<Float>()})
            {
                const auto green = paletteColor(Palette::GreenPhosphor, value);
                Assert::AreEqual(value, y(green), static_cast<Float>(1e-5), L"green", LINE_INFO());
                Assert::IsTrue(x(green) < static_cast<Float>(0.6) * value && z(green) < x(green), L"hue", LINE_INFO());
                const auto white = paletteColor(Palette::WhitePhosphor, value);
                Assert::AreEqual(value, z(white), static_cast<Float>(1e-5), L"blue", LINE_INFO());
                Assert::IsTrue(
                    x(white) > static_cast<Float>(0.6) * value && y(white) > x(white), L"white", LINE_INFO()
                );
            }
        }

        TEST_METHOD(valuesBeyondTheEndsAreTheEnds)
        {
            assertColor(
                paletteColor(Palette::Iron, One<Float>()), paletteColor(Palette::Iron, static_cast<Float>(7)), L"above"
            );
            assertColor(
                paletteColor(Palette::Iron, Zero<Float>()), paletteColor(Palette::Iron, NegativeOne<Float>()), L"below"
            );
            assertColor(
                paletteColor(Palette::Iron, Zero<Float>()),
                paletteColor(Palette::Iron, std::numeric_limits<Float>::quiet_NaN()), L"no number"
            );
        }
    };
}
