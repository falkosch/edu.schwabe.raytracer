#include "raytracing_tests.h"

#include <raytracing/common/float_array.h>
#include <raytracing/shading/color/automatic_span.h>
#include <raytracing/shading/heat/TemperatureScale.h>
#include <raytracing/shading/spectral/SensorResponse.h>
#include <raytracing/shading/spectral/built_in_sensor.h>

#include <vectorization.h>

#include <limits>
#include <vector>

namespace raytracer::test
{
    using namespace raytracer::color;

    TEST_CLASS (AutomaticSpanTest)
    {
        public
        :
        static constexpr auto Kelvin = static_cast<Float>(0.1);

        static const TemperatureScale& scale()
        {
            static const auto sensor = spectral::builtInSensor(spectral::Sensor::Thermal);
            return *sensor->getTemperatures();
        }

        static Float4 grey(const Float kelvin)
        {
            return zeroW(Float4(scale().signal(kelvin)));
        }

        // From nearly the coldest to nearly the warmest, but for single pixels far beyond
        TEST_METHOD(itSpansTheImagesTemperatures)
        {
            std::vector<Float4> image;
            for (auto index = 0; index < 1000; ++index)
            {
                image.push_back(grey(static_cast<Float>(280.0 + 0.03 * index)));
            }
            image[500] = grey(static_cast<Float>(1200));
            image[501] = grey(static_cast<Float>(100));
            const auto span = automaticSpan(image.data(), image.size(), scale());
            Assert::AreEqual(static_cast<Float>(280.3), span.low, Kelvin, L"low", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(309.7), span.high, Kelvin, L"high", LINE_INFO());
        }

        // An image of one temperature isn't stretched until its noise shows
        TEST_METHOD(anEvenImageKeepsALeastSpan)
        {
            const auto image = std::vector(64, grey(static_cast<Float>(300)));
            const auto span = automaticSpan(image.data(), image.size(), scale());
            Assert::AreEqual(static_cast<Float>(299), span.low, Kelvin, L"low", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(301), span.high, Kelvin, L"high", LINE_INFO());
        }

        TEST_METHOD(whatIsNoNumberTellsNothing)
        {
            auto image = std::vector(64, grey(static_cast<Float>(300)));
            for (auto index = Zero<ASizeT>(); index < ASizeT{32}; ++index)
            {
                image[index] = Float4(
                    index % 2 ? std::numeric_limits<Float>::quiet_NaN() : std::numeric_limits<Float>::infinity()
                );
            }
            const auto span = automaticSpan(image.data(), image.size(), scale());
            Assert::AreEqual(static_cast<Float>(301), span.high, Kelvin, L"high", LINE_INFO());
            const auto nothing = automaticSpan(image.data(), ASizeT{2}, scale());
            Assert::IsTrue(nothing.high > nothing.low, L"a span without a pixel", LINE_INFO());
        }
    };
}
