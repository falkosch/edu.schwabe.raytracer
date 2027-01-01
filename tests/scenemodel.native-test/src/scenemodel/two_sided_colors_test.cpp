#include "scenemodel_tests.h"

#include <raytracing/common/float_array.h>
#include <scenemodel/color_conversion.h>
#include <scenemodel/two_sided_colors.h>

namespace scenemodel::test
{
    TEST_CLASS (TwoSidedColorsTest)
    {
        [[nodiscard]] static Color measured(const Float first, const Float step, std::vector<Float> values)
        {
            return Color::ofSpectrum(std::make_shared<const SpectrumTable>(SpectrumTable{{}, first, step, std::move(values)}));
        }

        public
        :
        TEST_METHOD(pickedColoursAddUpPerChannel)
        {
            const auto colors = twoSidedColors(
                Color::linearSRGB(static_cast<Float>(0.1), static_cast<Float>(0.2), Zero<Float>()),
                Color::linearSRGB(static_cast<Float>(0.3), static_cast<Float>(0.2), Zero<Float>())
            );
            Assert::IsTrue(colors.diffusion.space == ColorSpace::LinearSRGB, L"picked", LINE_INFO());
            const auto tolerance = static_cast<Float>(1e-6);
            Assert::AreEqual(static_cast<Float>(0.4), x(colors.diffusion.values), tolerance, L"red", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(0.75), x(colors.translucency.values), tolerance, L"share", LINE_INFO());
            Assert::AreEqual(Half<Float>(), y(colors.translucency.values), tolerance, L"half", LINE_INFO());
            Assert::AreEqual(Zero<Float>(), z(colors.translucency.values), L"none of nothing", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(0.4), colors.most, tolerance, L"most", LINE_INFO());
        }

        TEST_METHOD(moreThanAllTheLightIsKeptAtOne)
        {
            const auto colors = twoSidedColors(Color::grey(static_cast<Float>(0.9)), Color::grey(static_cast<Float>(0.6)));
            Assert::AreEqual(One<Float>(), x(colors.diffusion.values), L"kept", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(0.4), x(colors.translucency.values), static_cast<Float>(1e-6),
                             L"the shares stay", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(1.5), colors.most, static_cast<Float>(1e-6), L"told", LINE_INFO());
            const auto tables = twoSidedColors(
                measured(static_cast<Float>(400), static_cast<Float>(100), {static_cast<Float>(0.9), Half<Float>()}),
                Color::grey(static_cast<Float>(0.6))
            );
            Assert::AreEqual(static_cast<Float>(1.5), tables.most, static_cast<Float>(1e-3), L"a table's too", LINE_INFO());
            for (const auto value : tables.diffusion.spectrum->values)
            {
                Assert::IsTrue(value <= One<Float>(), L"within 1", LINE_INFO());
            }
        }

        TEST_METHOD(measuredSpectraAddUpPerWavelength)
        {
            // what a leaf does: little of either in the red, much of both beyond 750 nm
            const auto reflected = measured(
                static_cast<Float>(400), static_cast<Float>(100),
                {static_cast<Float>(0.05), static_cast<Float>(0.12), static_cast<Float>(0.06), static_cast<Float>(0.3),
                 static_cast<Float>(0.45)}
            );
            const auto transmitted = measured(
                static_cast<Float>(500), static_cast<Float>(100),
                {static_cast<Float>(0.1), static_cast<Float>(0.02), static_cast<Float>(0.3), static_cast<Float>(0.5),
                 static_cast<Float>(0.5), static_cast<Float>(0.45)}
            );
            const auto colors = twoSidedColors(reflected, transmitted);
            const auto& sum = *colors.diffusion.spectrum;
            const auto& share = *colors.translucency.spectrum;
            Assert::AreEqual(static_cast<Float>(400), sum.first, L"from the first of both", LINE_INFO());
            Assert::AreEqual(One<Float>(), sum.step, L"every nm", LINE_INFO());
            Assert::AreEqual(ASizeT{601}, sum.values.size(), L"to the last of both", LINE_INFO());
            Assert::AreEqual(ASizeT{601}, share.values.size(), L"both", LINE_INFO());
            for (const auto wavelength : raytracer::floatArray({400, 437, 550, 600, 683, 700, 799, 800, 850, 950, 1000}))
            {
                const auto at = Float8(wavelength);
                const auto front = x1(reflected.spectrum->at(at));
                const auto behind = x1(transmitted.spectrum->at(at));
                const auto tolerance = static_cast<Float>(1e-5);
                Assert::AreEqual(front + behind, x1(sum.at(at)), tolerance, L"the sum", LINE_INFO());
                Assert::AreEqual(behind, x1(sum.at(at)) * x1(share.at(at)), tolerance, L"the far side's", LINE_INFO());
                Assert::AreEqual(
                    front, x1(sum.at(at)) * (One<Float>() - x1(share.at(at))), tolerance, L"the near side's", LINE_INFO()
                );
            }
            Assert::AreEqual(static_cast<Float>(0.95), colors.most, static_cast<Float>(1e-5), L"most", LINE_INFO());
        }

        TEST_METHOD(aPickedColourBesideASpectrumIsItsReflectance)
        {
            const auto green = Color::linearSRGB(static_cast<Float>(0.1), static_cast<Float>(0.3), static_cast<Float>(0.05));
            const auto colors =
                twoSidedColors(green, measured(static_cast<Float>(380), Zero<Float>(), {static_cast<Float>(0.2)}));
            const auto upsampled = reflectanceSpectrumOf(green);
            for (const auto wavelength : raytracer::floatArray({380, 450, 555, 640, 780}))
            {
                const auto at = Float8(wavelength);
                Assert::AreEqual(
                    x1(upsampled->at(at)) + static_cast<Float>(0.2), x1(colors.diffusion.spectrum->at(at)),
                    static_cast<Float>(1e-5), L"the sum", LINE_INFO()
                );
            }
        }
    };
}
