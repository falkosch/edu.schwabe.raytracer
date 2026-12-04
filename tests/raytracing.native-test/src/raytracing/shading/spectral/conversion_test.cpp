#include "raytracing_tests.h"
#include "raytracing/shading/spectral/conversion.h"
#include "raytracing/shading/spectral/wavelengths.h"

#include <vectorization.h>

namespace raytracer::test
{
    using namespace raytracer::spectral;

    TEST_CLASS (ConversionTest)
    {
        public
        :
        TEST_METHOD(monochromaticAt555nmProducesExpectedXYZ)
        {
            const auto s = monochromatic(static_cast<Float>(555), static_cast<Float>(555), One<Float>());
            const auto xyz = spectrumToXYZ(s, makeXYZContext(static_cast<Float>(555)));

            Assert::IsTrue(x(xyz) > static_cast<Float>(0.1), L"X from 555nm mono nonzero", LINE_INFO());
            Assert::IsTrue(y(xyz) > x(xyz), L"Y > X at 555nm (yBar peak)", LINE_INFO());
            Assert::IsTrue(z(xyz) < static_cast<Float>(0.01), L"Z near zero at 555nm", LINE_INFO());
        }

        TEST_METHOD(zeroSpectrumProducesBlackXYZ)
        {
            const auto s = Spectrum::zero();
            const auto xyz = spectrumToXYZ(s, makeXYZContext(static_cast<Float>(500)));

            Assert::AreEqual(Zero<Float>(), x(xyz), L"X is zero", LINE_INFO());
            Assert::AreEqual(Zero<Float>(), y(xyz), L"Y is zero", LINE_INFO());
            Assert::AreEqual(Zero<Float>(), z(xyz), L"Z is zero", LINE_INFO());
        }

        TEST_METHOD(xyzToDisplayRGBD65WhitePoint)
        {
            // D65 white point in XYZ
            const auto d65xyz =
                Float4{static_cast<Float>(0.95047), One<Float>(), static_cast<Float>(1.08883), Zero<Float>()};
            const auto rgb = xyzToDisplayRGB(d65xyz);

            Assert::AreEqual(One<Float>(), x(rgb.value), static_cast<Float>(0.01), L"R for D65 white", LINE_INFO());
            Assert::AreEqual(One<Float>(), y(rgb.value), static_cast<Float>(0.01), L"G for D65 white", LINE_INFO());
            Assert::AreEqual(One<Float>(), z(rgb.value), static_cast<Float>(0.01), L"B for D65 white", LINE_INFO());
        }

        TEST_METHOD(spectrumLinearityInXYZ)
        {
            const auto ctx = makeXYZContext(static_cast<Float>(500));
            const auto a = Spectrum::constant(One<Float>());
            const auto b = Spectrum::constant(Two<Float>());

            const auto xyzA = spectrumToXYZ(a, ctx);
            const auto xyzB = spectrumToXYZ(b, ctx);

            Assert::AreEqual(Two<Float>() * x(xyzA), x(xyzB), static_cast<Float>(0.01), L"X linearity", LINE_INFO());
            Assert::AreEqual(Two<Float>() * y(xyzA), y(xyzB), static_cast<Float>(0.01), L"Y linearity", LINE_INFO());
            Assert::AreEqual(Two<Float>() * z(xyzA), z(xyzB), static_cast<Float>(0.01), L"Z linearity", LINE_INFO());
        }

        TEST_METHOD(wComponentZeroInXYZOutput)
        {
            const auto s = Spectrum::constant(One<Float>());
            const auto xyz = spectrumToXYZ(s, makeXYZContext(static_cast<Float>(500)));
            Assert::AreEqual(Zero<Float>(), w(xyz), L"W component zero", LINE_INFO());
        }

        // Lane 7 used to be heroLambda metadata. Now it's a real spectral sample, so
        // energy in lane 7 must contribute to the XYZ integration.
        TEST_METHOD(lane7ContributesToXYZ)
        {
            // wavelengthsAt(380) lane 7 = 730nm — yBar(730nm) is small but nonzero.
            // Put a spike of energy in lane 7 only.
            auto s = Spectrum::zero();
            s.data[7] = static_cast<Float>(100);
            const auto xyz = spectrumToXYZ(s, makeXYZContext(static_cast<Float>(380)));
            Assert::IsTrue(x(xyz) > Zero<Float>(), L"X gets contribution from lane 7 (730nm)", LINE_INFO());
            Assert::IsTrue(y(xyz) > Zero<Float>(), L"Y gets contribution from lane 7 (730nm)", LINE_INFO());
        }

        TEST_METHOD(uniformSpectrumYieldsApproxNeutralXYZ)
        {
            // Spectrum::constant(1) covers all 8 lanes equally. After XYZ integration and
            // sRGB conversion this should be near the equal-energy white point (E illuminant,
            // CIE x=y=1/3), which after the renderer's XYZ->sRGB matrix and AgX view transform
            // is roughly perceptually neutral. We assert the linear xyz directly.
            const auto s = Spectrum::constant(One<Float>());
            const auto xyz = spectrumToXYZ(s, makeXYZContext(spectral::LAMBDA_MIN));
            Assert::AreEqual(x(xyz), y(xyz), static_cast<Float>(0.05), L"X ~ Y for equal-energy", LINE_INFO());
            Assert::AreEqual(y(xyz), z(xyz), static_cast<Float>(0.20), L"Y ~ Z for equal-energy", LINE_INFO());
        }
    };
}
