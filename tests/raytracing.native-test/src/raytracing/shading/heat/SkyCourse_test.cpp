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
#include <memory>
#include <numbers>
#include <tuple>
#include <vector>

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
            const auto [daylight, itself] =
                SkyShader::daylightAt({radians(30), radians(40)}, turbidity, ground(), Two<Float>(), context());
            const auto sun = shader.sun();
            Assert::IsTrue(sun.ofSky, L"a sky's sun", LINE_INFO());
            Assert::IsTrue(allTrue(sun.direction == itself.direction), L"its place", LINE_INFO());
            Assert::AreEqual(
                mean(context().emittanceOf(sun)), mean(itself.irradiance), Tolerance * mean(itself.irradiance),
                L"its light", LINE_INFO()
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
                {{{radians(20), Zero<Float>()}}, {{radians(50), radians(90)}}, {{radians(-30), radians(180)}},
                 {{radians(10), radians(270)}}},
                static_cast<Float>(3), ground(), One<Float>()
            );
            course.prepare(context());
            constexpr auto Hour = static_cast<Float>(3600);
            const auto sun = [&](const double hoursAgo)
            {
                return mean(course.ago(static_cast<Float>(hoursAgo) * Hour).sun(0).irradiance);
            };
            Assert::IsTrue(sun(0) > Zero<Float>() && sun(6) > sun(0), L"higher before", LINE_INFO());
            Assert::AreEqual(Zero<Float>(), sun(12), L"night", LINE_INFO());
            Assert::AreEqual(Half<Float>() * (sun(0) + sun(6)), sun(3), Tolerance * sun(6), L"between", LINE_INFO());
            Assert::AreEqual(sun(6), sun(30), Tolerance * sun(6), L"the day before", LINE_INFO());
            Assert::AreEqual(Half<Float>() * (sun(18) + sun(0)), sun(21), Tolerance * sun(6), L"into it", LINE_INFO());
            const auto direction = course.ago(static_cast<Float>(3) * Hour).sun(0).direction;
            Assert::AreEqual(One<Float>(), length3(direction), Tolerance, L"a direction", LINE_INFO());
        }

        // Two suns: their skies' sum and each its own way; one that is hidden gives none
        TEST_METHOD(everySunGoesItsWay)
        {
            const auto turbidity = static_cast<Float>(3);
            const auto courseOf = [&](std::vector<std::vector<sky::SkyLight>> times)
            {
                auto course = std::make_unique<SkyCourse>(std::move(times), turbidity, ground(), One<Float>());
                course->prepare(context());
                return course;
            };
            // now and 12 hours ago
            const auto high = sky::SkyLight{radians(60), Zero<Float>()};
            const auto low = sky::SkyLight{radians(10), radians(120)};
            auto hidden = low;
            hidden.uncovered = Zero<Float>();
            const auto both = courseOf({{high, low}, {low, hidden}});
            const auto first = courseOf({{high}, {low}});
            const auto second = courseOf({{low}, {hidden}});
            const auto direction = normalize3(Float4(Half<Float>(), One<Float>(), Half<Float>(), Zero<Float>()));
            for (const auto hours : {0.0, 5.0, 12.0})
            {
                const auto ago = static_cast<Float>(hours * 3600.0);
                const auto seen = both->ago(ago);
                Assert::AreEqual(Two<ASizeT>(), seen.suns.size(), L"two suns", LINE_INFO());
                const auto expected =
                    mean(first->ago(ago).radiance(direction)) + mean(second->ago(ago).radiance(direction));
                Assert::AreEqual(expected, mean(seen.radiance(direction)), Tolerance * expected, L"the sky's sum",
                                 LINE_INFO());
                for (auto index = Zero<ASizeT>(); index < Two<ASizeT>(); ++index)
                {
                    const auto alone = (index == Zero<ASizeT>() ? first : second)->ago(ago).sun(0);
                    const auto sun = seen.sun(index);
                    Assert::IsTrue(allTrue(alone.direction == sun.direction), L"its place", LINE_INFO());
                    Assert::IsTrue(allTrue(alone.irradiance.data == sun.irradiance.data), L"its light", LINE_INFO());
                }
            }
            Assert::AreEqual(Zero<Float>(), mean(both->ago(static_cast<Float>(12 * 3600)).sun(1).irradiance), L"hidden",
                             LINE_INFO());
            // none at all: darkness
            const auto dark = courseOf({{}, {}})->ago(Zero<Float>());
            Assert::IsTrue(dark.suns.empty() && mean(dark.radiance(direction)) == Zero<Float>(), L"dark", LINE_INFO());
        }
    };
}
