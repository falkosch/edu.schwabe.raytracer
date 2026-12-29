#include "raytracing_tests.h"

#include "../StubSceneShader.h"

#include <raytracing/shading/EmitterSPD.h>
#include <raytracing/shading/SpectralContext.h>
#include <raytracing/shading/heat/SkyCourse.h>
#include <raytracing/shading/heat/radiometer.h>
#include <raytracing/shading/shaders/SkyShader.h>
#include <raytracing/shading/spectral/SensorResponse.h>

#include <vectorization.h>

#include <cmath>
#include <numbers>
#include <tuple>

namespace raytracer::test
{
    TEST_CLASS (SkyCourseTest)
    {
        public
        :
        static constexpr auto Tolerance = static_cast<Float>(1e-3);

        static Float radians(const double degrees)
        {
            return static_cast<Float>(degrees * std::numbers::pi / 180.0);
        }

        // The context of the light that warms surfaces
        static const SpectralContext& context()
        {
            static const auto range = radiometer()->getRange();
            static const SpectralContext radiometric{range.heroAt(Half<Float>()), range.step(), radiometer().get()};
            return radiometric;
        }

        static std::array<double, sky::HosekWilkieBands> ground()
        {
            return SkyShader::groundAlbedo(zeroW(Float4(static_cast<Float>(0.2))));
        }

        static Float mean(const spectral::Spectrum& spectrum)
        {
            return horizontalSum(spectrum.data) / static_cast<Float>(spectral::SPECTRAL_SAMPLES);
        }

        TEST_METHOD(itsLightIsTheSkysOwn)
        {
            const auto turbidity = static_cast<Float>(3);
            const auto shader = SkyShader(radians(30), radians(40), turbidity, ground(), Two<Float>());
            const auto daylight =
                SkyShader::daylightAt({radians(30), radians(40)}, turbidity, ground(), Two<Float>(), context());
            const auto sun = shader.sun();
            Assert::IsTrue(sun.ofSky, L"a sky's sun", LINE_INFO());
            Assert::IsTrue(allTrue(sun.direction == daylight.sunDirection), L"its place", LINE_INFO());
            Assert::AreEqual(
                mean(context().emittanceOf(sun)), mean(daylight.sun), Tolerance * mean(daylight.sun), L"its light",
                LINE_INFO()
            );
            // what surfaces that face up, the sun and away from it take up of the sky and the ground: the model's own,
            // by 200000 directions evenly spread
            const StubSceneShader sceneShader{};
            const auto facing = Float4(std::sin(radians(40)), Zero<Float>(), -std::cos(radians(40)), Zero<Float>());
            // (upright ones as much on average: in line with the sun, whose glow isn't linear, somewhat less)
            for (const auto& [normal, tolerance, message] :
                 {std::tuple{OneY<Float4>(), 0.01, L"facing up"}, std::tuple{facing, 0.1, L"facing the sun"},
                  std::tuple{-facing, 0.1, L"facing away from it"}})
            {
                auto expected = 0.0;
                auto actual = 0.0;
                constexpr auto Directions = 200000;
                for (auto index = 0; index < Directions; ++index)
                {
                    const auto up = 2.0 * (index + 0.5) / Directions - 1.0;
                    const auto level = std::sqrt(1.0 - up * up);
                    const auto turn = 2.399963229728653 * index;
                    const auto direction = Float4(
                        static_cast<Float>(level * std::sin(turn)), static_cast<Float>(up),
                        static_cast<Float>(-level * std::cos(turn)), Zero<Float>()
                    );
                    const auto cosine = static_cast<double>(dot3(direction, normal));
                    if (cosine <= 0.0)
                    {
                        continue;
                    }
                    expected += cosine * static_cast<double>(
                        mean(shader.sample(sceneShader, BackgroundQuery{direction, context()}))
                    );
                    actual += cosine * static_cast<double>(mean(daylight.radiance(direction)));
                }
                Assert::AreEqual(expected, actual, tolerance * expected, message, LINE_INFO());
            }
        }

        TEST_METHOD(itGoesThroughTheDayAndRepeatsIt)
        {
            // four places: 6 hours apart, the third by night
            const auto course = SkyCourse(
                {Float2(radians(20), Zero<Float>()), Float2(radians(50), radians(90)),
                 Float2(radians(-30), radians(180)), Float2(radians(10), radians(270))},
                static_cast<Float>(3), ground(), One<Float>()
            );
            course.prepare(context());
            constexpr auto Hour = static_cast<Float>(3600);
            const auto sun = [&](const double hoursAgo)
            {
                return mean(course.ago(static_cast<Float>(hoursAgo) * Hour).sun);
            };
            Assert::IsTrue(sun(0) > Zero<Float>() && sun(6) > sun(0), L"higher before", LINE_INFO());
            Assert::AreEqual(Zero<Float>(), sun(12), L"night", LINE_INFO());
            Assert::AreEqual(Half<Float>() * (sun(0) + sun(6)), sun(3), Tolerance * sun(6), L"between", LINE_INFO());
            Assert::AreEqual(sun(6), sun(30), Tolerance * sun(6), L"the day before", LINE_INFO());
            Assert::AreEqual(Half<Float>() * (sun(18) + sun(0)), sun(21), Tolerance * sun(6), L"into it", LINE_INFO());
            const auto direction = course.ago(static_cast<Float>(3) * Hour).sunDirection;
            Assert::AreEqual(One<Float>(), length3(direction), Tolerance, L"a direction", LINE_INFO());
        }
    };
}
