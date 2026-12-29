#include "scenemodel_tests.h"

#include <raytracing/shading/heat/TemperatureScale.h>
#include <raytracing/shading/spectral/SensorResponse.h>
#include <raytracing/shading/spectral/built_in_sensor.h>
#include <scenemodel/device_compilation.h>

#include <cmath>

namespace scenemodel::test
{
    namespace
    {
        using raytracer::spectral::Sensor;

        [[nodiscard]] CameraModel cameraOf(const Sensor sensor)
        {
            CameraModel camera;
            camera.sensor = sensor;
            camera.device = DeviceModel{};
            return camera;
        }
    }

    TEST_CLASS(DeviceCompilationTest)
    {
    public:
        TEST_METHOD(onlyIntensifiersAndThermalCamerasHaveADevice)
        {
            for (const auto sensor : {Sensor::Observer, Sensor::Silicon, Sensor::ColorInfrared, Sensor::Ultraviolet})
            {
                Assert::IsFalse(compileDevice(cameraOf(sensor), One<Float>()).has_value(), L"none", LINE_INFO());
            }
            for (const auto sensor :
                 {Sensor::MultialkaliIntensifier, Sensor::GalliumArsenideIntensifier, Sensor::Thermal})
            {
                Assert::IsTrue(compileDevice(cameraOf(sensor), One<Float>()).has_value(), L"one", LINE_INFO());
                auto perfect = cameraOf(sensor);
                perfect.device.reset();
                Assert::IsFalse(compileDevice(perfect, One<Float>()).has_value(), L"a perfect one", LINE_INFO());
            }
        }

        // As the tube is measured: a spot of 0.2 mm under 108 microlux for 50 ms varies by its signal per 25
        TEST_METHOD(anIntensifiersElectronsGiveItsSignalToNoise)
        {
            constexpr auto Sensor3 = Sensor::GalliumArsenideIntensifier;
            constexpr auto White = static_cast<Float>(2);
            auto camera = cameraOf(Sensor3);
            camera.device->exposureTime = static_cast<Float>(0.05);
            const auto look = compileDevice(camera, White);
            Assert::IsTrue(look.has_value(), L"a look", LINE_INFO());
            // the signal under 108 microlux, and the spot's share of the square over the tube
            const auto signal = 1.08e-4 / static_cast<double>(photocathodeIlluminance(Sensor3, White));
            const auto spot = 3.14159265358979 * 0.1 * 0.1 / (17.5 * 17.5);
            const auto electrons = static_cast<double>(look->electrons) * signal * spot;
            Assert::AreEqual(25.0, std::sqrt(electrons), 0.01, L"signal per noise", LINE_INFO());
        }

        // Twice the light or the time, twice the electrons
        TEST_METHOD(electronsGoByTheLightAndTheTime)
        {
            auto camera = cameraOf(Sensor::MultialkaliIntensifier);
            const auto once = compileDevice(camera, One<Float>())->electrons;
            Assert::AreEqual(
                Two<Float>(), compileDevice(camera, Two<Float>())->electrons / once, static_cast<Float>(1e-5),
                L"the light", LINE_INFO()
            );
            camera.device->exposureTime *= Two<Float>();
            Assert::AreEqual(
                Two<Float>(), compileDevice(camera, One<Float>())->electrons / once, static_cast<Float>(1e-5),
                L"the time", LINE_INFO()
            );
        }

        // Tungsten's light is mostly infrared: both photocathodes find more in a lux of it than in one of an even
        // light, the third generation's the most
        TEST_METHOD(tungstenIsBrighterToTheTubesThanAnEvenLight)
        {
            const auto even = static_cast<Float>(0.8 / (4 * 1.44));
            const auto second = photocathodeIlluminance(Sensor::MultialkaliIntensifier, One<Float>());
            const auto third = photocathodeIlluminance(Sensor::GalliumArsenideIntensifier, One<Float>());
            Assert::IsTrue(second < even, L"generation 2", LINE_INFO());
            Assert::IsTrue(third < second, L"generation 3", LINE_INFO());
            Assert::IsTrue(third > even / static_cast<Float>(8), L"not by far", LINE_INFO());
        }

        TEST_METHOD(aThermalCamerasNoiseIsATemperatureDifference)
        {
            const auto look = compileDevice(cameraOf(Sensor::Thermal), One<Float>());
            Assert::IsTrue(look.has_value(), L"a look", LINE_INFO());
            const auto response = raytracer::spectral::builtInSensor(Sensor::Thermal);
            const auto& scale = *response->getTemperatures();
            const auto body = static_cast<Float>(303.15);
            Assert::AreEqual(
                static_cast<Float>(0.05), scale.temperature(scale.signal(body) + look->noise) - body,
                static_cast<Float>(0.002), L"50 mK", LINE_INFO()
            );
            Assert::AreEqual(static_cast<Float>(320), look->detectorPixels, L"pixels", LINE_INFO());
            Assert::IsFalse(look->roundWindow, L"not round", LINE_INFO());
            Assert::AreEqual(Zero<Float>(), look->electrons, L"no flashes", LINE_INFO());
        }

        TEST_METHOD(noHaloAndNoWindowWhereNoneIsAskedFor)
        {
            auto camera = cameraOf(Sensor::GalliumArsenideIntensifier);
            const auto usual = compileDevice(camera, One<Float>());
            Assert::AreEqual(static_cast<Float>(0.4 / 17.5), usual->haloRadius, static_cast<Float>(1e-6), L"0.4 mm",
                             LINE_INFO());
            Assert::IsTrue(usual->haloShare > Zero<Float>() && usual->roundWindow, L"usual", LINE_INFO());
            camera.device->haloDiameter = Zero<Float>();
            camera.device->roundWindow = false;
            const auto look = compileDevice(camera, One<Float>());
            Assert::AreEqual(Zero<Float>(), look->haloShare, L"no halo", LINE_INFO());
            Assert::IsFalse(look->roundWindow, L"no window", LINE_INFO());
        }
    };
}
