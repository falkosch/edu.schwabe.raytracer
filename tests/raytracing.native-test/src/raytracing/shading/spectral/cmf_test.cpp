#include "raytracing_tests.h"
#include "raytracing/shading/spectral/cmf.h"
#include "raytracing/shading/spectral/wavelengths.h"

#include <vectorization.h>

namespace raytracer::test
{
    using namespace raytracer::spectral;

    TEST_CLASS (CmfTest)
    {
        public
        :
        TEST_METHOD(yBarPeakAt555nm)
        {
            const auto wavelengths = wavelengthsAt(static_cast<Float>(555));
            const auto cmf = cmfAt(wavelengths);
            Assert::AreEqual(One<Float>(), x1(cmf.yBar), static_cast<Float>(0.01), L"yBar peak at 555nm", LINE_INFO());
        }

        TEST_METHOD(cmfNearZeroAtBoundaries)
        {
            const auto wavelengths = wavelengthsAt(static_cast<Float>(380));
            const auto cmf = cmfAt(wavelengths);
            Assert::IsTrue(x1(cmf.xBar) < static_cast<Float>(0.01), L"xBar near zero at 380nm", LINE_INFO());
            Assert::IsTrue(x1(cmf.yBar) < static_cast<Float>(0.001), L"yBar near zero at 380nm", LINE_INFO());
            Assert::IsTrue(x1(cmf.zBar) < static_cast<Float>(0.01), L"zBar near zero at 380nm", LINE_INFO());
        }

        // The CIE's functions go on beyond the raytracer's range: the ends of its tables, 0 beyond those
        TEST_METHOD(functionsEndWithTheirTables)
        {
            const auto cmf = cmfAt(Float8(
                static_cast<Float>(340), static_cast<Float>(359), static_cast<Float>(360), static_cast<Float>(370),
                static_cast<Float>(800), static_cast<Float>(830), static_cast<Float>(831), static_cast<Float>(1000)
            ));
            for (const auto outside : {0, 1, 6, 7})
            {
                Assert::AreEqual(Zero<Float>(), cmf.yBar[outside], L"none", LINE_INFO());
                Assert::AreEqual(Zero<Float>(), cmf.xBar[outside], L"none", LINE_INFO());
            }
            for (const auto within : {2, 3, 4, 5})
            {
                Assert::IsTrue(cmf.yBar[within] > Zero<Float>(), L"some", LINE_INFO());
            }
            Assert::AreEqual(
                static_cast<Float>(0.00001239), x4(cmf.yBar), static_cast<Float>(1e-7), L"370 nm", LINE_INFO()
            );
            Assert::AreEqual(
                static_cast<Float>(0.0000037029), x5(cmf.yBar), static_cast<Float>(1e-9), L"800 nm", LINE_INFO()
            );
        }

        TEST_METHOD(xBarHasTwoPeaks)
        {
            const auto w1 = wavelengthsAt(static_cast<Float>(440));
            const auto cmf1 = cmfAt(w1);
            Assert::IsTrue(x1(cmf1.xBar) > static_cast<Float>(0.3), L"xBar first peak > 0.3 at 440nm", LINE_INFO());

            const auto w2 = wavelengthsAt(static_cast<Float>(600));
            const auto cmf2 = cmfAt(w2);
            Assert::IsTrue(x1(cmf2.xBar) > One<Float>(), L"xBar second peak > 1.0 at 600nm", LINE_INFO());
        }

        // Each function per its own peak, the largest of the three: 1 at the peaks, within [0, 1], small at the ends
        TEST_METHOD(visibilityIsEachFunctionPerItsPeak)
        {
            for (const auto peak : {445, 555, 600})
            {
                Assert::AreEqual(
                    One<Float>(), x1(visibilityAt(cmfAt(wavelengthsAt(static_cast<Float>(peak))))), L"at a peak",
                    LINE_INFO()
                );
            }
            for (auto step = 0; step < 50; ++step)
            {
                const auto visibility = visibilityAt(cmfAt(wavelengthsAt(static_cast<Float>(380 + step))));
                Assert::IsTrue(
                    allTrue(visibility >= Zero<Float8>()) && allTrue(visibility <= One<Float8>()), L"within [0, 1]",
                    LINE_INFO()
                );
            }
            Assert::AreEqual(
                static_cast<Float>(0.0107), x1(visibilityAt(cmfAt(wavelengthsAt(static_cast<Float>(700))))),
                static_cast<Float>(0.0005), L"700 nm: x-bar's", LINE_INFO()
            );
            Assert::AreEqual(
                static_cast<Float>(0.0036), x1(visibilityAt(cmfAt(wavelengthsAt(static_cast<Float>(380))))),
                static_cast<Float>(0.0005), L"380 nm: z-bar's", LINE_INFO()
            );
        }

        TEST_METHOD(zBarPeakInBlueRegion)
        {
            const auto wavelengths = wavelengthsAt(static_cast<Float>(445));
            const auto cmf = cmfAt(wavelengths);
            Assert::IsTrue(x1(cmf.zBar) > static_cast<Float>(1.7), L"zBar peak > 1.7 at 445nm", LINE_INFO());
        }

        TEST_METHOD(allValuesNonNegative)
        {
            // 380 to 730 nm in steps of 50
            for (auto step = Zero<ASizeT>(); step < 8; ++step)
            {
                const auto hero = static_cast<Float>(380 + 50 * step);
                const auto w = wavelengthsAt(hero);
                const auto cmf = cmfAt(w);
                const Float xvals[] = {
                    x1(cmf.xBar), x2(cmf.xBar), x3(cmf.xBar), x4(cmf.xBar),
                    x5(cmf.xBar), x6(cmf.xBar), x7(cmf.xBar), x8(cmf.xBar)
                };
                const Float yvals[] = {
                    x1(cmf.yBar), x2(cmf.yBar), x3(cmf.yBar), x4(cmf.yBar),
                    x5(cmf.yBar), x6(cmf.yBar), x7(cmf.yBar), x8(cmf.yBar)
                };
                const Float zvals[] = {
                    x1(cmf.zBar), x2(cmf.zBar), x3(cmf.zBar), x4(cmf.zBar),
                    x5(cmf.zBar), x6(cmf.zBar), x7(cmf.zBar), x8(cmf.zBar)
                };
                for (ASizeT i = 0; i < SPECTRAL_SAMPLES; ++i)
                {
                    Assert::IsTrue(xvals[i] >= Zero<Float>(), L"xBar non-negative", LINE_INFO());
                    Assert::IsTrue(yvals[i] >= Zero<Float>(), L"yBar non-negative", LINE_INFO());
                    Assert::IsTrue(zvals[i] >= Zero<Float>(), L"zBar non-negative", LINE_INFO());
                }
            }
        }

        TEST_METHOD(interpolationBetweenTableEntries)
        {
            const auto wavelengths = wavelengthsAt(static_cast<Float>(382.5));
            const auto cmf = cmfAt(wavelengths);
            const auto expected = static_cast<Float>(0.5 * (0.001368 + 0.002236));
            Assert::AreEqual(
                expected, x1(cmf.xBar), static_cast<Float>(1e-5), L"interpolation at 382.5nm", LINE_INFO()
            );
        }
    };
}
