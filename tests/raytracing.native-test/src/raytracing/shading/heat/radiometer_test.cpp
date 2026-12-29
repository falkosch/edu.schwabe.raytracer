#include "raytracing_tests.h"

#include <raytracing/shading/heat/radiometer.h>
#include <raytracing/shading/spectral/SensorResponse.h>
#include <raytracing/shading/spectral/cmf.h>

#include <vectorization.h>

namespace raytracer::test
{
    TEST_CLASS (RadiometerTest)
    {
        public
        :
        TEST_METHOD(reachesFrom350To1100)
        {
            const auto& range = radiometer()->getRange();
            Assert::AreEqual(static_cast<Float>(350), range.first, L"start", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(750), range.width, L"width", LINE_INFO());
        }

        // A flat spectrum of p watts per nanometre has 683 p times the integral of y-bar in lumens
        TEST_METHOD(aFlatSpectrumsWattsFollowFromItsLumens)
        {
            auto integral = 0.0;
            for (auto step = 0; step < 50; ++step)
            {
                const auto wavelengths = spectral::wavelengthsAt(
                    spectral::LAMBDA_MIN + static_cast<Float>(step) + Half<Float>()
                );
                integral += static_cast<double>(horizontalSum(spectral::cmfAt(wavelengths).yBar));
            }
            Assert::AreEqual(
                static_cast<Float>(750.0 / (683.0 * integral)), wattsPerLux(), static_cast<Float>(1e-5),
                L"about a hundredth of a watt", LINE_INFO()
            );
        }
    };
}
