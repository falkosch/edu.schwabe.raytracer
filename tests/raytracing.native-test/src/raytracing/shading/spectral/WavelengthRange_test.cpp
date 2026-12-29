#include "raytracing_tests.h"

#include <raytracing/common/float_array.h>
#include <raytracing/shading/spectral/WavelengthRange.h>
#include <raytracing/shading/spectral/wavelengths.h>

#include <vectorization.h>

namespace raytracer::test
{
    using namespace raytracer::spectral;

    TEST_CLASS (WavelengthRangeTest)
    {
        public
        :
        // The default is the observer's range, whose wavelengths are bit for bit those of the constants
        TEST_METHOD(theVisibleRangeIsTheDefault)
        {
            const WavelengthRange range;
            Assert::IsTrue(range.isVisible(), L"visible", LINE_INFO());
            Assert::AreEqual(LAMBDA_MIN, range.first, L"from", LINE_INFO());
            Assert::AreEqual(LAMBDA_MAX, range.last(), L"to", LINE_INFO());
            Assert::AreEqual(DELTA_LAMBDA, range.step(), L"step", LINE_INFO());
            for (const auto hero : {380, 397, 455, 612, 779})
            {
                const auto lambda = static_cast<Float>(hero) + Half<Float>();
                Assert::IsTrue(
                    allTrue(wavelengthsAt(lambda) == wavelengthsAt(lambda, range)), L"the same wavelengths", LINE_INFO()
                );
            }
        }

        // Heat begins where warm things emit more than the sun lends them
        TEST_METHOD(heatIsAnotherRange)
        {
            Assert::IsFalse(WavelengthRange{}.isThermal(), L"visible light", LINE_INFO());
            const WavelengthRange infrared{static_cast<Float>(700), static_cast<Float>(400)};
            Assert::IsFalse(infrared.isThermal(), L"near infrared", LINE_INFO());
            const WavelengthRange heat{static_cast<Float>(8000), static_cast<Float>(6000)};
            Assert::IsTrue(heat.isThermal(), L"8 to 14 micrometres", LINE_INFO());
        }

        // The contexts of a frame take the first step in turn, but for heat, whose signal would depend on the pixel
        TEST_METHOD(heatHasOneHeroWavelength)
        {
            const WavelengthRange light{static_cast<Float>(700), static_cast<Float>(400)};
            const WavelengthRange heat{static_cast<Float>(8000), static_cast<Float>(6000)};
            for (const auto share : floatArray({0, 0.0625, 0.5, 0.9375}))
            {
                Assert::AreEqual(
                    static_cast<Float>(700) + share * static_cast<Float>(50), light.heroAt(share),
                    static_cast<Float>(1e-3), L"by the share", LINE_INFO()
                );
                Assert::AreEqual(
                    static_cast<Float>(8375), heat.heroAt(share), static_cast<Float>(1e-3), L"the middle", LINE_INFO()
                );
            }
        }

        // The hero wavelength in the first lane, the others a step apart, wrapped into the range
        TEST_METHOD(wavelengthsLieAStepApartWithinTheRange)
        {
            const WavelengthRange range{static_cast<Float>(700), static_cast<Float>(400)};
            Assert::IsFalse(range.isVisible(), L"another range", LINE_INFO());
            const auto wavelengths = wavelengthsAt(static_cast<Float>(1010), range);
            const auto expected = Float8(
                static_cast<Float>(1010), static_cast<Float>(1060), static_cast<Float>(710), static_cast<Float>(760),
                static_cast<Float>(810), static_cast<Float>(860), static_cast<Float>(910), static_cast<Float>(960)
            );
            Assert::IsTrue(
                allTrue(abs(wavelengths - expected) < Float8(static_cast<Float>(1e-3))), L"wrapped", LINE_INFO()
            );
        }
    };
}
