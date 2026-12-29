#include "raytracing_tests.h"

#include <raytracing/shading/color/palette_color.h>
#include <raytracing/shading/color/show_temperatures.h>
#include <raytracing/shading/heat/TemperatureScale.h>
#include <raytracing/shading/spectral/SensorResponse.h>
#include <raytracing/shading/spectral/built_in_sensor.h>

#include <vectorization.h>

#include <vector>

namespace raytracer::test
{
    using namespace raytracer::color;

    TEST_CLASS (ShowTemperaturesTest)
    {
        public
        :
        // Each pixel in the palette's colour at its temperature's place in the span, more than a vector of them and a
        // rest, what lies beyond the span in its ends' colours
        TEST_METHOD(temperaturesShowInThePalette)
        {
            const auto sensor = spectral::builtInSensor(spectral::Sensor::Thermal);
            const auto& scale = *sensor->getTemperatures();
            const auto span = TemperatureSpan{static_cast<Float>(280), static_cast<Float>(320)};
            std::vector<Float4> image;
            std::vector<Float> places;
            for (auto index = 0; index < 13; ++index)
            {
                const auto kelvin = static_cast<Float>(270 + 5 * index);
                image.push_back(zeroW(Float4(scale.signal(kelvin))));
                places.push_back(
                    clamp((kelvin - span.low) / (span.high - span.low), Zero<Float>(), One<Float>())
                );
            }
            for (const auto palette : {Palette::Iron, Palette::WhiteHot, Palette::BlackHot, Palette::Rainbow})
            {
                std::vector shown(image.size(), Zero<Float4>());
                showTemperatures(image.data(), shown.data(), image.size(), scale, span, palette);
                for (auto index = Zero<ASizeT>(); index < image.size(); ++index)
                {
                    Assert::IsTrue(
                        allTrue3(
                            abs(paletteColor(palette, places[index]) - shown[index]) < Float4(static_cast<Float>(5e-3))
                        ),
                        L"the palette's colour", LINE_INFO()
                    );
                }
            }
        }
    };
}
