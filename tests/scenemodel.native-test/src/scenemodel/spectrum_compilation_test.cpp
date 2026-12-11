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
    };
}
