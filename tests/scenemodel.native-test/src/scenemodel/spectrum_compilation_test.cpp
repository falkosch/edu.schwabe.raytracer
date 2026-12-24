#include "scenemodel_tests.h"

#include <raytracing/common/float_array.h>
#include <raytracing/shading/spectral/wavelengths.h>

#include <vector>

namespace scenemodel::test
{
    namespace
    {
        SpectrumTable rising()
        {
            const auto values = raytracer::floatArray({0.2, 0.6, 1.0, 0.4});
            return {
                {}, static_cast<Float>(400), static_cast<Float>(100), std::vector<Float>(values.begin(), values.end())
            };
        }

        SpectrumTable flat(const Float value)
        {
            return {{}, static_cast<Float>(380), Zero<Float>(), {value}};
        }

        Float chromaticityX(const Float4& xyz) noexcept
        {
            return x(xyz) / (x(xyz) + y(xyz) + z(xyz));
        }

        Float chromaticityY(const Float4& xyz) noexcept
        {
            return y(xyz) / (x(xyz) + y(xyz) + z(xyz));
        }
    }

    TEST_CLASS (SpectrumCompilationTest)
    {
        public
        :
        // As a reflectance the table is kept as it is
        TEST_METHOD(aReflectanceIsTheTableAsItIs)
        {
            const auto table = rising();
            const auto spectrum = reflectanceSpectrum(table);
            // between the table's values (at a kink, the tent's mean is below it)
            const auto wavelengths = raytracer::spectral::wavelengthsAt(static_cast<Float>(425));
            const auto means = spectrum->meanAt(wavelengths, One<Float>());
            const auto values = table.at(wavelengths);
            for (auto lane = Zero<ASizeT>(); lane < 8; ++lane)
            {
                Assert::AreEqual(values[lane], means[lane], static_cast<Float>(1e-3), L"the table", LINE_INFO());
            }
        }

        // A table outside 0 and 1 (values written into a scene, bands summed) reflects or transmits within them: more
        // light than arrives would give a path light. As light, what is below 0 is no light, what is above 1 more
        TEST_METHOD(aReflectanceStaysWithinZeroAndOne)
        {
            // the means' tolerance, as for the table as it is
            constexpr auto Tolerance = static_cast<Float>(2e-3);
            const auto values = raytracer::floatArray({-0.5, 45, 0.25, 2});
            const SpectrumTable table{
                {}, static_cast<Float>(400), static_cast<Float>(100), std::vector<Float>(values.begin(), values.end())
            };
            const auto clampedValues = raytracer::floatArray({0, 1, 0.25, 1});
            const SpectrumTable clamped{
                {}, table.first, table.step, std::vector<Float>(clampedValues.begin(), clampedValues.end())
            };
            const auto spectrum = reflectanceSpectrum(table);
            // between the table's values (at a kink, the tent's mean is off it)
            for (const auto hero : {385, 405, 425})
            {
                const auto wavelengths = raytracer::spectral::wavelengthsAt(static_cast<Float>(hero));
                const auto means = spectrum->meanAt(wavelengths, One<Float>());
                const auto expected = clamped.at(wavelengths);
                for (auto lane = Zero<ASizeT>(); lane < 8; ++lane)
                {
                    Assert::IsTrue(means[lane] >= -Tolerance && means[lane] <= One<Float>() + Tolerance, L"within",
                                   LINE_INFO());
                    Assert::AreEqual(expected[lane], means[lane], Tolerance, L"the clamped values' table",
                                     LINE_INFO());
                }
            }
            Assert::AreEqual(
                y(lightThrough(flat(Zero<Float>()))->xyz()), y(lightThrough(flat(NegativeOne<Float>()))->xyz()),
                static_cast<Float>(1e-6), L"no negative light", LINE_INFO()
            );
            Assert::AreEqual(static_cast<Float>(2), y(lightThrough(flat(static_cast<Float>(2)))->xyz()),
                             static_cast<Float>(2e-3), L"more light", LINE_INFO());
        }

        // As light D65 through it, at the luminance and in the colour it has under D65; a light's colour at
        // luminance 1
        TEST_METHOD(lightThroughItHasItsColour)
        {
            const auto white = lightThrough(flat(One<Float>()))->xyz();
            Assert::AreEqual(One<Float>(), y(white), static_cast<Float>(1e-3), L"D65's luminance", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(0.3127), chromaticityX(white), static_cast<Float>(5e-4), L"D65's x",
                             LINE_INFO());
            Assert::AreEqual(static_cast<Float>(0.3290), chromaticityY(white), static_cast<Float>(5e-4), L"D65's y",
                             LINE_INFO());
            Assert::AreEqual(Half<Float>(), y(lightThrough(flat(Half<Float>()))->xyz()), static_cast<Float>(1e-3),
                             L"half of it", LINE_INFO());

            const auto table = rising();
            const auto colour = spectrumXYZ(table);
            const auto light = lightThrough(table)->xyz();
            const auto unit = unitLightThrough(table)->xyz();
            Assert::AreEqual(y(colour), y(light), static_cast<Float>(2e-3), L"its luminance", LINE_INFO());
            Assert::AreEqual(One<Float>(), y(unit), static_cast<Float>(1e-4), L"a light's colour", LINE_INFO());
            const auto colourXYZ = convert<Float4>(colour);
            for (const auto& xyz : {light, unit})
            {
                Assert::AreEqual(chromaticityX(colourXYZ), chromaticityX(xyz), static_cast<Float>(1e-3), L"x",
                                 LINE_INFO());
                Assert::AreEqual(chromaticityY(colourXYZ), chromaticityY(xyz), static_cast<Float>(1e-3), L"y",
                                 LINE_INFO());
            }
        }

        // A measured emission is the table as it is, 0 beyond it, at luminance 1; one value the same power at every
        // wavelength (the equal-energy white)
        TEST_METHOD(emissionIsTheTableAtLuminanceOne)
        {
            const auto spectrum = emissionSpectrum(rising());
            Assert::AreEqual(One<Float>(), y(spectrum->xyz()), static_cast<Float>(1e-4), L"luminance 1", LINE_INFO());
            // lanes 380, 430, ..., 730 nm, over 10 nm (narrower tents lose digits of the integral's float differences)
            const auto wavelengths = raytracer::spectral::wavelengthsAt(raytracer::spectral::LAMBDA_MIN);
            const auto means = spectrum->meanAt(wavelengths, static_cast<Float>(5));
            const auto tolerance = static_cast<Float>(1e-4) * means[5];
            Assert::AreEqual(Zero<Float>(), means[0], tolerance, L"none before it", LINE_INFO());
            Assert::AreEqual(Zero<Float>(), means[7], tolerance, L"none after it", LINE_INFO());
            // 480 and 630 nm: 0.52 and 0.82 of the table, linear between its values
            Assert::AreEqual(static_cast<Float>(0.82) / static_cast<Float>(0.52), means[5] / means[2],
                             static_cast<Float>(1e-3), L"its proportions", LINE_INFO());

            const auto white = emissionSpectrum(flat(static_cast<Float>(7)))->xyz();
            Assert::AreEqual(One<Float>(), y(white), static_cast<Float>(1e-4), L"luminance 1", LINE_INFO());
            Assert::AreEqual(One<Float>() / static_cast<Float>(3), chromaticityX(white), static_cast<Float>(2e-3),
                             L"E's x", LINE_INFO());
            Assert::AreEqual(One<Float>() / static_cast<Float>(3), chromaticityY(white), static_cast<Float>(2e-3),
                             L"E's y", LINE_INFO());
        }
    };
}
