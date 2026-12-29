#include "raytracing_tests.h"

#include <raytracing/shading/color/palette_color.h>
#include <raytracing/shading/color/show_signal.h>
#include <raytracing/shading/color/view_transform.h>

#include <vectorization.h>

#include <array>

namespace raytracer::test
{
    using namespace raytracer::color;

    TEST_CLASS (ShowSignalTest)
    {
        public
        :
        // Without a palette it is agx() of the scaled colours, bit for bit
        TEST_METHOD(coloursShowThroughAgx)
        {
            const std::array colors{
                Float4(static_cast<Float>(0.3), static_cast<Float>(0.1), static_cast<Float>(0.7), Zero<Float>()),
                zeroW(Float4(static_cast<Float>(5))), Zero<Float4>()
            };
            const auto scale = static_cast<Float>(1.5);
            std::array<Float4, 3> shown;
            showSignal(colors.data(), shown.data(), colors.size(), scale, std::nullopt);
            for (auto index = Zero<ASizeT>(); index < colors.size(); ++index)
            {
                Assert::IsTrue(allTrue(agx(colors[index] * Float4(scale)) == shown[index]), L"agx", LINE_INFO());
            }
        }

        // With one, a grey takes the palette's colour for the value agx() shows it with
        TEST_METHOD(greysShowInThePalette)
        {
            const std::array greys{
                zeroW(Float4(static_cast<Float>(0.02))), zeroW(Float4(static_cast<Float>(0.18))), zeroW(One<Float4>())
            };
            std::array<Float4, 3> shown;
            showSignal(greys.data(), shown.data(), greys.size(), One<Float>(), Palette::Iron);
            for (auto index = Zero<ASizeT>(); index < greys.size(); ++index)
            {
                const auto expected = paletteColor(Palette::Iron, y(agx(greys[index])));
                Assert::IsTrue(
                    allTrue(abs(expected - shown[index]) < Float4(static_cast<Float>(1e-6))), L"iron", LINE_INFO()
                );
            }
        }
    };
}
