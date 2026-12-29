#include "raytracing_tests.h"

#include <raytracing/shading/spectral/CumulativeSpectrum.h>
#include <raytracing/shading/spectral/SensorResponse.h>
#include <raytracing/shading/spectral/built_in_sensor.h>
#include <raytracing/shading/spectral/wavelengths.h>

#include <vectorization.h>

#include <array>

namespace raytracer::test
{
    using namespace raytracer::spectral;

    TEST_CLASS (BuiltInSensorTest)
    {
        public
        :
        static constexpr std::array Devices{
            Sensor::Silicon, Sensor::Infrared, Sensor::ColorInfrared, Sensor::ColorInfraredFilm,
            Sensor::MultialkaliIntensifier, Sensor::GalliumArsenideIntensifier, Sensor::Ultraviolet
        };

        // The relative response of the channel at the wavelength (nm)
        static Float response(const Sensor sensor, const int wavelength, const ASizeT channel = Zero<ASizeT>())
        {
            return x1(builtInSensor(sensor)->responsesAt(Float8(static_cast<Float>(wavelength)))[channel]);
        }

        TEST_METHOD(theObserverIsNoDevice)
        {
            Assert::IsTrue(builtInSensor(Sensor::Observer) == nullptr, L"none", LINE_INFO());
            Assert::IsTrue(
                builtInSensor(Sensor::Silicon) == builtInSensor(Sensor::Silicon), L"one of each", LINE_INFO()
            );
        }

        // Each context sees something in every channel (so a flat spectrum is white to it), within the wavelengths that
        // the lamps' spectra cover
        TEST_METHOD(everyContextSeesAllChannels)
        {
            for (const auto device : Devices)
            {
                const auto sensor = builtInSensor(device);
                const auto& range = sensor->getRange();
                Assert::IsTrue(
                    range.first >= CumulativeSpectrum::First && range.last() <= CumulativeSpectrum::Last,
                    L"within the spectra", LINE_INFO()
                );
                constexpr auto Strata = 64;
                for (auto stratum = 0; stratum < Strata; ++stratum)
                {
                    const auto shift = (static_cast<Float>(stratum) + Half<Float>()) / static_cast<Float>(Strata);
                    const auto hero = range.first + shift * range.step();
                    const auto white =
                        sensor->signalAt(wavelengthsAt(hero, range)).displayOf(Spectrum{One<Float8>()}).value;
                    for (auto channel = Zero<ASizeT>(); channel < ASizeT{3}; ++channel)
                    {
                        Assert::AreEqual(One<Float>(), white[channel], static_cast<Float>(1e-4), L"white", LINE_INFO());
                    }
                }
            }
        }

        // What each device is for
        TEST_METHOD(devicesSeeTheirWavelengths)
        {
            Assert::IsTrue(response(Sensor::Silicon, 550) > Zero<Float>(), L"silicon sees green", LINE_INFO());
            Assert::IsTrue(response(Sensor::Silicon, 850) > Zero<Float>(), L"and infrared", LINE_INFO());
            Assert::AreEqual(Zero<Float>(), response(Sensor::Infrared, 650), L"the filter's red", LINE_INFO());
            Assert::IsTrue(
                response(Sensor::Infrared, 800) > response(Sensor::Infrared, 1050), L"the filter's infrared",
                LINE_INFO()
            );
            // green, red, near infrared
            Assert::IsTrue(response(Sensor::ColorInfrared, 560, 0) > Zero<Float>(), L"green", LINE_INFO());
            Assert::IsTrue(response(Sensor::ColorInfrared, 660, 1) > Zero<Float>(), L"red", LINE_INFO());
            Assert::IsTrue(response(Sensor::ColorInfrared, 840, 2) > Zero<Float>(), L"infrared", LINE_INFO());
            Assert::AreEqual(Zero<Float>(), response(Sensor::ColorInfrared, 840, 1), L"not red", LINE_INFO());
            // generation 3 is ahead of generation 2 in the near infrared, and ends before 940 nm
            const auto share = [](const Sensor sensor) { return response(sensor, 850) / response(sensor, 550); };
            Assert::IsTrue(
                share(Sensor::GalliumArsenideIntensifier) > share(Sensor::MultialkaliIntensifier), L"infrared",
                LINE_INFO()
            );
            Assert::IsTrue(
                response(Sensor::GalliumArsenideIntensifier, 940)
                    < static_cast<Float>(0.02) * response(Sensor::GalliumArsenideIntensifier, 800),
                L"940 nm is dark to it", LINE_INFO()
            );
            Assert::IsTrue(response(Sensor::Ultraviolet, 365) > Zero<Float>(), L"ultraviolet", LINE_INFO());
        }

        // A thermal camera alone measures temperatures, in one channel from 8 to 14 micrometres
        TEST_METHOD(theThermalCameraSeesHeat)
        {
            const auto thermal = builtInSensor(Sensor::Thermal);
            Assert::IsTrue(thermal->getRange().isThermal(), L"its range", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(8000), thermal->getRange().first, L"from", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(14000), thermal->getRange().last(), static_cast<Float>(0.01), L"to",
                             LINE_INFO());
            Assert::AreEqual(One<ASizeT>(), thermal->getChannelCount(), L"one channel", LINE_INFO());
            Assert::IsTrue(response(Sensor::Thermal, 10000) > Zero<Float>(), L"10 micrometres", LINE_INFO());
            Assert::IsTrue(thermal->getTemperatures() != nullptr, L"temperatures", LINE_INFO());
            for (const auto device : Devices)
            {
                Assert::IsTrue(builtInSensor(device)->getTemperatures() == nullptr, L"light", LINE_INFO());
            }
        }
    };
}
