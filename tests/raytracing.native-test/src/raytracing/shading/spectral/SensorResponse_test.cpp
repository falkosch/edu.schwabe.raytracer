#include "raytracing_tests.h"

#include <raytracing/shading/spectral/CumulativeSpectrum.h>
#include <raytracing/shading/spectral/SensorResponse.h>
#include <raytracing/shading/spectral/cmf.h>
#include <raytracing/shading/spectral/conversion.h>
#include <raytracing/shading/spectral/wavelengths.h>

#include <vectorization.h>

#include <vector>

namespace raytracer::test
{
    using namespace raytracer::spectral;

    namespace
    {
        // A sensor of the observer's range whose one channel is y-bar
        [[nodiscard]] SensorResponse luminanceSensor()
        {
            constexpr ASizeT Values = 81;
            constexpr auto Step = static_cast<Float>(5);
            std::vector<Float> yBar;
            for (auto index = Zero<ASizeT>(); index < Values; ++index)
            {
                yBar.push_back(x1(cmfAt(Float8(LAMBDA_MIN + Step * static_cast<Float>(index))).yBar));
            }
            return SensorResponse(WavelengthRange(), LAMBDA_MIN, Step, std::move(yBar));
        }

        // Three channels, each a box of 100 nm from 700 nm on, shown as blue, green and red
        [[nodiscard]] SensorResponse threeBands()
        {
            const auto band = [](const ASizeT from)
            {
                std::vector<Float> values(31, Zero<Float>());
                std::fill_n(values.begin() + static_cast<std::ptrdiff_t>(from), 11, Two<Float>());
                return values;
            };
            return SensorResponse(
                WavelengthRange{static_cast<Float>(700), static_cast<Float>(300)}, static_cast<Float>(700),
                static_cast<Float>(10), {band(0), band(10), band(20)},
                MFloat4x4(OneZ<Float4>(), OneY<Float4>(), OneX<Float4>(), Zero<Float4>())
            );
        }
    }

    TEST_CLASS (SensorResponseTest)
    {
        public
        :
        // A flat spectrum of 1 is 1 in every channel, whatever the context's wavelengths and the response's scale
        TEST_METHOD(aFlatSpectrumIsWhite)
        {
            const auto sensor = threeBands();
            Assert::AreEqual(ASizeT{3}, sensor.getChannelCount(), L"channels", LINE_INFO());
            for (const auto shift : {static_cast<Float>(0.1), static_cast<Float>(17), static_cast<Float>(36.9)})
            {
                const auto signal =
                    sensor.signalAt(wavelengthsAt(sensor.getRange().first + shift, sensor.getRange()));
                const auto shown = signal.displayOf(Spectrum{One<Float8>()}).value;
                for (auto channel = Zero<ASizeT>(); channel < ASizeT{3}; ++channel)
                {
                    Assert::AreEqual(One<Float>(), shown[channel], static_cast<Float>(1e-5), L"white", LINE_INFO());
                }
                Assert::AreEqual(
                    One<Float>(), signal.brightnessOf(Spectrum{One<Float8>()}), static_cast<Float>(1e-5),
                    L"as bright", LINE_INFO()
                );
            }
        }

        // Light in the first channel's band alone shows in its colour, here blue
        TEST_METHOD(channelsShowInTheirColours)
        {
            const auto sensor = threeBands();
            const auto wavelengths = wavelengthsAt(static_cast<Float>(705), sensor.getRange());
            const auto light = select(wavelengths < Float8(static_cast<Float>(795)), One<Float8>(), Zero<Float8>());
            const auto shown = sensor.signalAt(wavelengths).displayOf(Spectrum{light}).value;
            Assert::AreEqual(Zero<Float>(), x(shown), L"no red", LINE_INFO());
            Assert::AreEqual(Zero<Float>(), y(shown), L"no green", LINE_INFO());
            Assert::AreEqual(One<Float>(), z(shown), static_cast<Float>(1e-5), L"blue", LINE_INFO());
        }

        // One channel shows as a grey, and y-bar's gives the luminance
        TEST_METHOD(theLuminancesSensorGivesTheLuminance)
        {
            const auto sensor = luminanceSensor();
            const auto light = Float8(
                static_cast<Float>(0.3), static_cast<Float>(1.2), static_cast<Float>(0.1), Two<Float>(),
                static_cast<Float>(0.7), static_cast<Float>(0.4), static_cast<Float>(5), One<Float>()
            );
            for (const auto hero : {static_cast<Float>(383), static_cast<Float>(401.7), static_cast<Float>(428)})
            {
                const auto luminance = y(spectrumToXYZ(Spectrum{light}, makeXYZContext(hero)));
                const auto signal = sensor.signalAt(wavelengthsAt(hero));
                const auto shown = signal.displayOf(Spectrum{light}).value;
                const auto tolerance = static_cast<Float>(1e-5) * luminance;
                Assert::AreEqual(luminance, x(shown), tolerance, L"red", LINE_INFO());
                Assert::AreEqual(luminance, y(shown), tolerance, L"green", LINE_INFO());
                Assert::AreEqual(luminance, z(shown), tolerance, L"blue", LINE_INFO());
                Assert::AreEqual(
                    luminance, signal.brightnessOf(Spectrum{light}), tolerance, L"brightness", LINE_INFO()
                );
            }
            // a lamp's too, whose spectrum has the luminance 1
            Assert::AreEqual(
                One<Float>(),
                sensor.brightnessOf(CumulativeSpectrum::narrowBand(static_cast<Float>(550), static_cast<Float>(30))),
                static_cast<Float>(2e-3), L"a band of luminance 1", LINE_INFO()
            );
            Assert::AreEqual(
                One<Float>(), sensor.whiteBrightness(), static_cast<Float>(2e-3), L"D65 of luminance 1", LINE_INFO()
            );
        }

        // The responses are linear between the table's values and 0 beyond them
        TEST_METHOD(responsesAreZeroBeyondTheirTable)
        {
            const auto sensor = SensorResponse(
                WavelengthRange{static_cast<Float>(700), static_cast<Float>(400)}, static_cast<Float>(800),
                static_cast<Float>(100), {One<Float>(), static_cast<Float>(3)}
            );
            const auto [response, second, third] = sensor.responsesAt(
                Float8(
                    static_cast<Float>(700), static_cast<Float>(799), static_cast<Float>(800), static_cast<Float>(825),
                    static_cast<Float>(850), static_cast<Float>(900), static_cast<Float>(901), static_cast<Float>(1100)
                )
            );
            const auto expected = Float8(
                Zero<Float>(), Zero<Float>(), One<Float>(), static_cast<Float>(1.5), Two<Float>(),
                static_cast<Float>(3), Zero<Float>(), Zero<Float>()
            );
            Assert::IsTrue(
                allTrue(abs(response - expected) < Float8(static_cast<Float>(1e-4))), L"the table", LINE_INFO()
            );
            Assert::IsTrue(
                allTrue(second == Zero<Float8>()) && allTrue(third == Zero<Float8>()), L"no other channels", LINE_INFO()
            );
            const auto visibility = sensor.visibilityAt(Float8(static_cast<Float>(900)));
            Assert::AreEqual(One<Float>(), x1(visibility), static_cast<Float>(1e-6), L"per its peak", LINE_INFO());
        }

        // Spectra in bins: flat ones are white, and light in one bin counts by the bin's share of the response
        TEST_METHOD(binsAreConstantOverAStep)
        {
            const auto sensor = SensorResponse(
                WavelengthRange{static_cast<Float>(700), static_cast<Float>(400)}, static_cast<Float>(700),
                static_cast<Float>(400), {One<Float>(), One<Float>()}
            );
            const auto signal = sensor.binnedSignal();
            Assert::AreEqual(
                One<Float>(), x(signal.displayOf(Spectrum{One<Float8>()}).value), static_cast<Float>(1e-5), L"flat",
                LINE_INFO()
            );
            const auto oneBin = Float8(One<Float4>(), Zero<Float4>());
            Assert::AreEqual(
                Half<Float>(), x(signal.displayOf(Spectrum{oneBin}).value), static_cast<Float>(1e-5), L"four of eight",
                LINE_INFO()
            );
        }
    };
}
