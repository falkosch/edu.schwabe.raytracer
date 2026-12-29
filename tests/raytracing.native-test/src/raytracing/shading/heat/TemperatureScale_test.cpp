#include "raytracing_tests.h"

#include <raytracing/common/float_array.h>
#include <raytracing/shading/heat/TemperatureScale.h>
#include <raytracing/shading/spectral/SensorResponse.h>
#include <raytracing/shading/spectral/built_in_sensor.h>

#include <vectorization.h>

#include <cmath>

namespace raytracer::test
{
    TEST_CLASS (TemperatureScaleTest)
    {
        public
        :
        // A blackbody's radiance from 8 to 14 micrometres (any scale), in steps of 10 nm
        static double radiance(const double kelvin)
        {
            auto sum = 0.0;
            for (auto step = 0; step < 600; ++step)
            {
                const auto micrometres = 8.005 + 0.01 * step;
                sum += 1.0 / (std::pow(micrometres, 5) * std::expm1(14387.76877 / (micrometres * kelvin)));
            }
            return sum;
        }

        TEST_METHOD(onlyAThermalCameraHasOne)
        {
            Assert::IsTrue(
                spectral::builtInSensor(spectral::Sensor::Thermal)->getTemperatures() != nullptr, L"thermal",
                LINE_INFO()
            );
            Assert::IsTrue(
                spectral::builtInSensor(spectral::Sensor::Infrared)->getTemperatures() == nullptr, L"light", LINE_INFO()
            );
        }

        // The signal of a blackbody is its radiance over the camera's band, per that of 300 K: by 8 wavelengths 0.4 %
        // less at 1200 K, 0.05 % at 373 K
        TEST_METHOD(aSignalIsTheBandsRadiance)
        {
            const auto sensor = spectral::builtInSensor(spectral::Sensor::Thermal);
            const auto& scale = *sensor->getTemperatures();
            for (const auto kelvin : {200.0, 253.0, 293.15, 310.0, 373.0, 1200.0})
            {
                const auto expected = radiance(kelvin) / radiance(300.0);
                Assert::AreEqual(
                    static_cast<Float>(expected), scale.signal(static_cast<Float>(kelvin)),
                    static_cast<Float>(5e-3 * expected), L"Planck's law over 8 to 14 micrometres", LINE_INFO()
                );
            }
        }

        // A signal reads as the temperature it comes from: within a hundredth of a kelvin where a camera is used
        TEST_METHOD(aSignalReadsAsItsTemperature)
        {
            const auto sensor = spectral::builtInSensor(spectral::Sensor::Thermal);
            const auto& scale = *sensor->getTemperatures();
            for (const auto kelvin : floatArray({200.0, 233.15, 273.15, 293.15, 309.0, 373.15, 600.0}))
            {
                Assert::AreEqual(
                    kelvin, scale.temperature(scale.signal(kelvin)), static_cast<Float>(0.01), L"back", LINE_INFO()
                );
            }
            Assert::AreEqual(
                static_cast<Float>(2000), scale.temperature(scale.signal(static_cast<Float>(2000))), One<Float>(),
                L"a flame's", LINE_INFO()
            );
        }

        TEST_METHOD(whatLiesBeyondTheScaleReadsAsItsEnds)
        {
            const auto sensor = spectral::builtInSensor(spectral::Sensor::Thermal);
            const auto& scale = *sensor->getTemperatures();
            Assert::AreEqual(
                TemperatureScale::Least, scale.temperature(Zero<Float>()), static_cast<Float>(0.01), L"no signal",
                LINE_INFO()
            );
            Assert::AreEqual(
                TemperatureScale::Most, scale.temperature(static_cast<Float>(1e6)), One<Float>(), L"too much",
                LINE_INFO()
            );
        }
    };
}
