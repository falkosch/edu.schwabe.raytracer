#include "scenemodel_tests.h"

#include <raytracing/shading/sky/Heavens.h>
#include <raytracing/shading/sky/sunlight.h>

#include <cmath>
#include <optional>

namespace scenemodel::test
{
    TEST_CLASS(SkyCompilationTest)
    {
        [[nodiscard]] static CompiledSky compiled(const BackgroundModel& background)
        {
            static const auto noise = std::make_shared<const raytracer::WispNoise>(static_cast<UInt_32>(1));
            return compileSky(background, [](UInt_32) { return noise; });
        }

        [[nodiscard]] static BackgroundModel sky()
        {
            BackgroundModel background;
            background.kind = BackgroundKind::Sky;
            background.time = static_cast<Float>(12);
            return background;
        }

        [[nodiscard]] static Float luminanceOf(const raytracer::sky::SkyLight& light)
        {
            return light.perSunlight ? raytracer::sky::luminanceOf(*light.perSunlight) : One<Float>();
        }

        // The start of a moon's orbit in the ecliptic that brings it nearest to the sun, or farthest from it
        [[nodiscard]] static Float startNearSun(BackgroundModel background, const Float sign)
        {
            auto best = Zero<Float>();
            auto greatest = static_cast<Float>(-2);
            for (auto step = 0; step < 3600; ++step)
            {
                background.bodies.back().orbit.start = static_cast<Float>(step) / static_cast<Float>(10);
                const auto places = celestialPlaces(background);
                const auto cosine = sign * dot3(places.suns[0].direction, places.bodies.back().place.direction);
                if (cosine > greatest)
                {
                    greatest = cosine;
                    best = background.bodies.back().orbit.start;
                }
            }
            return best;
        }

    public:
        // The default sun is the Sun as the sky's model has it: its images stay what they were
        TEST_METHOD(theDefaultSunIsTheModels)
        {
            const auto lights = compiled(sky()).lights;
            Assert::AreEqual(One<ASizeT>(), lights.size(), L"one", LINE_INFO());
            const raytracer::sky::SkyLight standard;
            Assert::IsNull(lights[0].perSunlight.get(), L"the Sun's light", LINE_INFO());
            Assert::AreEqual(standard.angularRadius, lights[0].angularRadius, L"its disc", LINE_INFO());
            Assert::AreEqual(One<Float>(), lights[0].uncovered, L"nothing before it", LINE_INFO());
            Assert::IsTrue(lights[0].hasCourse && !lights[0].isBody, L"a sun with its day", LINE_INFO());
            Assert::IsNull(firstSunlight(sky()).get(), L"the Sun's over the day", LINE_INFO());
        }

        TEST_METHOD(whatIsOffIsNoLight)
        {
            auto background = sky();
            background.sun.brightness = Zero<Float>();
            Assert::AreEqual(One<ASizeT>(), skyLightCount(background), L"a dark one under air", LINE_INFO());
            const auto dark = compiled(background).lights;
            Assert::AreEqual(One<ASizeT>(), dark.size(), L"as many", LINE_INFO());
            Assert::AreEqual(Zero<Float>(), dark[0].uncovered, L"dark", LINE_INFO());
            background.air = false;
            Assert::AreEqual(Zero<ASizeT>(), skyLightCount(background), L"none in space", LINE_INFO());
            Assert::IsTrue(compiled(background).lights.empty(), L"none", LINE_INFO());
            background.suns.emplace_back();
            background.bodies.emplace_back();
            background.bodies.emplace_back();
            background.bodies.back().brightness = Zero<Float>();
            Assert::AreEqual(Two<ASizeT>(), skyLightCount(background), L"a sun and a moon", LINE_INFO());
            const auto both = compiled(background);
            Assert::AreEqual(Two<ASizeT>(), both.lights.size(), L"a sun and a moon", LINE_INFO());
            Assert::IsFalse(both.lights[0].hasCourse, L"not the first sun", LINE_INFO());
            Assert::IsTrue(both.lights[1].isBody, L"the moon", LINE_INFO());
            Assert::AreEqual(Two<ASizeT>(), both.bodies.size(), L"a dark moon is seen", LINE_INFO());
            background.kind = BackgroundKind::Color;
            Assert::AreEqual(Zero<ASizeT>(), skyLightCount(background), L"a colour", LINE_INFO());
        }

        // Twice as far it looks half as large and gives a quarter of the light; a cooler one gives redder light
        TEST_METHOD(aSunsLightFollowsFromItsSizeAndTemperature)
        {
            auto background = sky();
            const auto closer = compiled(background).lights[0].angularRadius;
            background.sun.orbit.distance *= Two<Float>();
            const auto farther = compiled(background).lights[0];
            Assert::AreEqual(Half<Float>() * closer, farther.angularRadius, static_cast<Float>(1e-7), L"half as large",
                             LINE_INFO());
            Assert::AreEqual(static_cast<Float>(0.25), farther.perSunlight->values[20], static_cast<Float>(1e-3),
                             L"a quarter", LINE_INFO());
            background.sun = SunModel{};
            background.sun.temperature = static_cast<Float>(3500);
            const auto cool = compiled(background).lights[0].perSunlight;
            Assert::IsTrue(cool->values[10] < Half<Float>() * cool->values[40], L"redder", LINE_INFO());
        }

        // The full Moon gives 14 magnitudes less light than the Sun; the new one what the Earth's light makes of it, a
        // ten-thousandth of that, and nothing where it doesn't circle the planet
        TEST_METHOD(theMoonIsAsBrightAsItIs)
        {
            auto background = sky();
            background.time = Zero<Float>();
            auto& moon = background.bodies.emplace_back();
            moon.orbit.inclination = static_cast<Float>(1.5);
            moon.orbit.period = static_cast<Float>(1e6);
            moon.orbit.start = startNearSun(background, NegativeOne<Float>());
            const auto full = luminanceOf(compiled(background).lights[1]);
            const auto ofSun = raytracer::sky::luminanceOf(raytracer::sky::tabulatedLight(
                [](const Float8&) { return One<Float8>(); }
            ));
            Assert::AreEqual(static_cast<Float>(2.5e-6), full / ofSun, static_cast<Float>(0.8e-6), L"the full Moon",
                             LINE_INFO());

            background.time = static_cast<Float>(12);
            moon.orbit.start = startNearSun(background, One<Float>());
            const auto dark = luminanceOf(compiled(background).lights[1]) / full;
            Assert::IsTrue(dark > static_cast<Float>(0.5e-4) && dark < static_cast<Float>(3e-4), L"earthshine",
                           LINE_INFO());
        }

        // A moon before the sun takes its light away by the share of its disc that it covers
        TEST_METHOD(aMoonEclipsesTheSun)
        {
            auto background = sky();
            auto& moon = background.bodies.emplace_back();
            moon.orbit.inclination = Zero<Float>();
            moon.orbit.period = static_cast<Float>(1e6);
            moon.orbit.distance = static_cast<Float>(3.8e6);
            moon.radius = static_cast<Float>(1e5);
            moon.orbit.start = startNearSun(background, One<Float>());
            const auto lights = compiled(background).lights;
            Assert::IsTrue(lights[0].uncovered < static_cast<Float>(1e-3), L"covered", LINE_INFO());
            moon.orbit.start += static_cast<Float>(30);
            Assert::AreEqual(One<Float>(), compiled(background).lights[0].uncovered, L"beside it", LINE_INFO());

            // half as large as the sun: a quarter of it, whatever the sun's brightness
            moon.radius = static_cast<Float>(3.8e6 * 0.00445 / 2);
            moon.orbit.start = startNearSun(background, One<Float>());
            const auto places = celestialPlaces(background);
            const auto apart = length3(places.suns[0].direction - places.bodies[0].place.direction);
            if (apart < static_cast<Float>(0.002))
            {
                Assert::AreEqual(static_cast<Float>(0.75), compiled(background).lights[0].uncovered,
                                 static_cast<Float>(0.02), L"a quarter of it", LINE_INFO());
            }
        }

        // The bodies come the nearest first, whatever their order in the scene
        TEST_METHOD(theNearestBodyComesFirst)
        {
            auto background = sky();
            background.bodies.resize(2);
            background.bodies[0].orbit.distance = static_cast<Float>(9e5);
            background.bodies[0].orbit.start = Zero<Float>();
            const auto places = celestialPlaces(background);
            const auto bodies = compiled(background).bodies;
            Assert::IsTrue(allTrue(places.bodies[1].place.direction == bodies[0].getDirection()), L"the near one",
                           LINE_INFO());
            Assert::IsTrue(allTrue(places.bodies[0].place.direction == bodies[1].getDirection()), L"the far one",
                           LINE_INFO());
        }
    };
}
