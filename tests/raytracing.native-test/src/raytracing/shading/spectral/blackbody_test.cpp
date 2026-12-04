#include "raytracing_tests.h"

#include <raytracing/common/float_array.h>
#include "raytracing/shading/spectral/blackbody.h"
#include "raytracing/shading/spectral/wavelengths.h"

#include <vectorization.h>

namespace raytracer::test
{
    using namespace raytracer::spectral;

    TEST_CLASS (BlackbodyTest)
    {
        public
        :
        TEST_METHOD(zeroTemperatureProducesZero)
        {
            const auto w = wavelengthsAt(static_cast<Float>(500));
            const auto b = blackbody(Zero<Float>(), w);
            Assert::AreEqual(Zero<Float>(), x1(b), L"lane 0 zero", LINE_INFO());
            Assert::AreEqual(Zero<Float>(), x4(b), L"lane 3 zero", LINE_INFO());
            Assert::AreEqual(Zero<Float>(), x8(b), L"lane 7 zero", LINE_INFO());
        }

        TEST_METHOD(allOutputsNonNegative)
        {
            const auto temps = floatArray({1000, 2856, 5778, 10000});
            for (const auto T : temps)
            {
                const auto w = wavelengthsAt(static_cast<Float>(380));
                const auto b = blackbody(T, w);
                const Float vals[] = {x1(b), x2(b), x3(b), x4(b), x5(b), x6(b), x7(b), x8(b)};
                for (ASizeT i = 0; i < SPECTRAL_SAMPLES; ++i)
                {
                    Assert::IsTrue(vals[i] > Zero<Float>(), L"positive output", LINE_INFO());
                }
            }
        }

        TEST_METHOD(wienDisplacementLaw)
        {
            // For T=5778K, peak ~502nm. Lanes near peak should be larger than wings.
            const auto w = wavelengthsAt(static_cast<Float>(380));
            const auto b = blackbody(static_cast<Float>(5778), w);

            const auto atWing380 = x1(b);
            const auto nearPeak = x3(b);
            const auto atRedWing = x7(b);

            Assert::IsTrue(nearPeak > atWing380, L"near peak > 380nm wing", LINE_INFO());
            Assert::IsTrue(nearPeak > atRedWing, L"near peak > red wing", LINE_INFO());
        }

        TEST_METHOD(hotterObjectPeaksAtShorterWavelength)
        {
            // At 450nm: hotter star should emit more than cooler star
            const auto w = wavelengthsAt(static_cast<Float>(400));
            const auto cool = blackbody(static_cast<Float>(3000), w);
            const auto hot = blackbody(static_cast<Float>(10000), w);

            // At shorter wavelengths, hot blackbody dominates
            const auto ratio450 = x2(hot) / x2(cool);
            // At longer wavelengths, ratio should be smaller
            const auto ratio700 = x7(hot) / x7(cool);

            Assert::IsTrue(ratio450 > ratio700, L"hot/cool ratio larger at short wavelengths", LINE_INFO());
        }

        TEST_METHOD(scalesWithTemperature)
        {
            const auto w = wavelengthsAt(static_cast<Float>(500));
            const auto cool = blackbody(static_cast<Float>(3000), w);
            const auto hot = blackbody(static_cast<Float>(6000), w);

            auto sumCool = Zero<Float>(), sumHot = Zero<Float>();
            const Float coolVals[] = {
                x1(cool), x2(cool), x3(cool), x4(cool),
                x5(cool), x6(cool), x7(cool), x8(cool)
            };
            const Float hotVals[] = {
                x1(hot), x2(hot), x3(hot), x4(hot),
                x5(hot), x6(hot), x7(hot), x8(hot)
            };
            for (ASizeT i = 0; i < 8; ++i)
            {
                sumCool += coolVals[i];
                sumHot += hotVals[i];
            }

            Assert::IsTrue(sumHot > sumCool, L"hotter produces more total power", LINE_INFO());
        }

        TEST_METHOD(negativeTemperatureProducesZero)
        {
            const auto w = wavelengthsAt(static_cast<Float>(500));
            const auto b = blackbody(static_cast<Float>(-100), w);
            Assert::AreEqual(Zero<Float>(), x1(b), L"negative temp zero lane 0", LINE_INFO());
            Assert::AreEqual(Zero<Float>(), x4(b), L"negative temp zero lane 3", LINE_INFO());
            Assert::AreEqual(Zero<Float>(), x8(b), L"negative temp zero lane 7", LINE_INFO());
        }

        TEST_METHOD(veryHighTemperatureNoInfOrNaN)
        {
            const auto w = wavelengthsAt(static_cast<Float>(380));
            const auto b = blackbody(static_cast<Float>(50000), w);
            const Float vals[] = {x1(b), x2(b), x3(b), x4(b), x5(b), x6(b), x7(b), x8(b)};
            for (ASizeT i = 0; i < SPECTRAL_SAMPLES; ++i)
            {
                Assert::IsFalse(std::isnan(vals[i]), L"no NaN at extreme temperature", LINE_INFO());
                Assert::IsFalse(std::isinf(vals[i]), L"no Inf at extreme temperature", LINE_INFO());
                Assert::IsTrue(vals[i] > Zero<Float>(), L"positive at extreme temperature", LINE_INFO());
            }
        }

        TEST_METHOD(veryLowTemperatureNoNaN)
        {
            const auto w = wavelengthsAt(static_cast<Float>(500));
            const auto b = blackbody(One<Float>(), w);
            const Float vals[] = {x1(b), x2(b), x3(b), x4(b), x5(b), x6(b), x7(b), x8(b)};
            for (ASizeT i = 0; i < SPECTRAL_SAMPLES; ++i)
            {
                Assert::IsFalse(std::isnan(vals[i]), L"no NaN at 1K", LINE_INFO());
                Assert::IsTrue(vals[i] >= Zero<Float>(), L"non-negative at 1K", LINE_INFO());
            }
        }

        TEST_METHOD(wrappedWavelengthsProduceValidOutput)
        {
            const auto w = wavelengthsAt(static_cast<Float>(740));
            const auto b = blackbody(static_cast<Float>(5778), w);
            const Float vals[] = {x1(b), x2(b), x3(b), x4(b), x5(b), x6(b), x7(b), x8(b)};
            for (ASizeT i = 0; i < SPECTRAL_SAMPLES; ++i)
            {
                Assert::IsTrue(vals[i] > Zero<Float>(), L"positive with wrapped wavelengths", LINE_INFO());
                Assert::IsFalse(std::isnan(vals[i]), L"no NaN with wrapped wavelengths", LINE_INFO());
            }
        }
    };
}
