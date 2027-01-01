#include "scenemodel_tests.h"

#include <raytracing/shading/sky/Heavens.h>
#include <raytracing/shading/sky/HosekWilkieSky.h>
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

        // The share of the sun's light that a disc before its middle hides, its radius per the sun's: the sun is
        // darker towards its rim (by rings, at 560 nm)
        [[nodiscard]] static Float hiddenMiddle(const double ratio)
        {
            constexpr auto Rings = 2000;
            auto hidden = 0.0;
            auto whole = 0.0;
            for (auto ring = 0; ring < Rings; ++ring)
            {
                const auto share = (ring + 0.5) / Rings;
                const auto light =
                    share * raytracer::sky::HosekWilkieSky::limbDarkeningAt(6, std::sqrt(1.0 - share * share));
                whole += light;
                hidden += share < ratio ? light : 0.0;
            }
            return static_cast<Float>(hidden / whole);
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
        // The default sun at its mean distance is the Sun as the sky's model has it; in January it is 1.7 % nearer
        TEST_METHOD(theDefaultSunIsTheModels)
        {
            auto background = sky();
            background.day = static_cast<Float>(4);
            const auto january = compiled(background).lights[0].perSunlight;
            Assert::AreEqual(static_cast<Float>(1.0343), january->values[20], static_cast<Float>(1e-4), L"in January",
                             LINE_INFO());
            background.sun.orbit.eccentricity = Zero<Float>();
            const auto lights = compiled(background).lights;
            Assert::AreEqual(One<ASizeT>(), lights.size(), L"one", LINE_INFO());
            const raytracer::sky::SkyLight standard;
            Assert::IsNull(lights[0].perSunlight.get(), L"the Sun's light", LINE_INFO());
            Assert::AreEqual(standard.angularRadius, lights[0].angularRadius, L"its disc", LINE_INFO());
            Assert::AreEqual(One<Float>(), lights[0].uncovered, L"nothing before it", LINE_INFO());
            Assert::IsTrue(lights[0].hasCourse && !lights[0].isBody, L"a sun with its day", LINE_INFO());
        }

        // For their course over a day: the suns as the sky has them, without its moons
        TEST_METHOD(theSunsAlone)
        {
            auto background = sky();
            background.suns.resize(2);
            background.suns[1].brightness = Zero<Float>();
            background.bodies.emplace_back();
            static const auto noise = std::make_shared<const raytracer::WispNoise>(static_cast<UInt_32>(1));
            const auto suns = compileSuns(background, [](UInt_32) { return noise; });
            const auto lights = compiled(background).lights;
            Assert::AreEqual(Two<ASizeT>(), suns.size(), L"those that shine", LINE_INFO());
            Assert::AreEqual(static_cast<ASizeT>(3), lights.size(), L"and the moon", LINE_INFO());
            for (auto index = Zero<ASizeT>(); index < suns.size(); ++index)
            {
                Assert::AreEqual(lights[index].elevation, suns[index].elevation, L"where it stands", LINE_INFO());
                Assert::AreEqual(lights[index].distance, suns[index].distance, L"as far away", LINE_INFO());
                Assert::IsTrue(suns[index].hasCourse, L"with its day", LINE_INFO());
            }
            background.kind = BackgroundKind::Color;
            Assert::IsTrue(compileSuns(background, [](UInt_32) { return noise; }).empty(), L"a colour", LINE_INFO());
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
            Assert::IsTrue(both.lights[0].hasCourse && !both.lights[0].isBody, L"a sun", LINE_INFO());
            Assert::IsTrue(both.lights[1].isBody, L"the moon", LINE_INFO());
            Assert::AreEqual(Two<ASizeT>(), both.bodies.size(), L"a dark moon is seen", LINE_INFO());
            background.kind = BackgroundKind::Color;
            Assert::AreEqual(Zero<ASizeT>(), skyLightCount(background), L"a colour", LINE_INFO());
        }

        // Twice as far it looks half as large and gives a quarter of the light; a cooler one gives redder light
        TEST_METHOD(aSunsLightFollowsFromItsSizeAndTemperature)
        {
            auto background = sky();
            background.sun.orbit.eccentricity = Zero<Float>();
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
            // (beside the planet's shadow)
            moon.orbit.inclination = static_cast<Float>(3);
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

        // What the Sun gives the Moon warms it as it does: some 390 K where it stands above, the same with a sun of
        // half the radius and four times the brightness, and less far away
        TEST_METHOD(aSunWarmsAMoon)
        {
            auto background = sky();
            background.time = Zero<Float>();
            auto& moon = background.bodies.emplace_back();
            moon.orbit.inclination = static_cast<Float>(3);
            moon.orbit.period = static_cast<Float>(1e6);
            moon.rotationPeriod = static_cast<Float>(27.3);
            moon.plains = Zero<Float>();
            moon.craters = Zero<Float>();
            moon.orbit.start = startNearSun(background, NegativeOne<Float>());
            const auto noon = [&]
            {
                const auto body = compiled(background).bodies.front();
                return body.heat(body.getDirection(), Zero<Float>()).surface;
            };
            const auto near390 = noon();
            Assert::AreEqual(static_cast<Float>(385), near390, static_cast<Float>(8), L"noon", LINE_INFO());
            background.sun.radius *= Half<Float>();
            background.sun.brightness = static_cast<Float>(4);
            Assert::AreEqual(near390, noon(), static_cast<Float>(0.1), L"as much power", LINE_INFO());
            background.sun.orbit.distance *= static_cast<Float>(4);
            moon.orbit.start = startNearSun(background, NegativeOne<Float>());
            Assert::AreEqual(Half<Float>() * near390, noon(), static_cast<Float>(6), L"a sixteenth", LINE_INFO());
        }

        // A moon before the sun takes its light away by the share of its disc that it covers
        TEST_METHOD(aMoonEclipsesTheSun)
        {
            auto background = sky();
            auto& moon = background.bodies.emplace_back();
            moon.orbit.inclination = Zero<Float>();
            moon.orbit.period = static_cast<Float>(1e6);
            moon.orbit.distance = static_cast<Float>(3.8e6);
            moon.orbit.eccentricity = Zero<Float>();
            moon.radius = static_cast<Float>(1e5);
            moon.orbit.start = startNearSun(background, One<Float>());
            const auto lights = compiled(background).lights;
            Assert::IsTrue(lights[0].uncovered < static_cast<Float>(1e-3), L"covered", LINE_INFO());
            moon.orbit.start += static_cast<Float>(30);
            Assert::AreEqual(One<Float>(), compiled(background).lights[0].uncovered, L"beside it", LINE_INFO());

            // half as large as the sun: a quarter of its disc, the brighter middle, whatever the sun's brightness
            moon.radius = static_cast<Float>(3.8e6 * 0.00445 / 2);
            moon.orbit.start = startNearSun(background, One<Float>());
            const auto places = celestialPlaces(background);
            const auto apart = length3(places.suns[0].direction - places.bodies[0].place.direction);
            if (apart < static_cast<Float>(0.002))
            {
                Assert::AreEqual(One<Float>() - hiddenMiddle(0.5), compiled(background).lights[0].uncovered,
                                 static_cast<Float>(0.02), L"a quarter of it", LINE_INFO());
                Assert::IsTrue(hiddenMiddle(0.5) > static_cast<Float>(0.29), L"more than its area", LINE_INFO());
            }
        }

        // The full moon in the planet's shadow: next to nothing without air, with it the red light that the air bends
        // there, some ten magnitudes less than the full moon's
        TEST_METHOD(thePlanetEclipsesItsMoon)
        {
            auto background = sky();
            auto& moon = background.bodies.emplace_back();
            moon.orbit.period = static_cast<Float>(1e6);
            const auto lightAt = [&](const double inclination)
            {
                moon.orbit.inclination = static_cast<Float>(inclination);
                moon.orbit.node = Zero<Float>();
                // (opposite the sun from the planet's middle)
                auto best = Zero<Float>();
                auto least = Two<Float>();
                for (auto step = 0; step < 3600; ++step)
                {
                    moon.orbit.start = static_cast<Float>(step) / static_cast<Float>(10);
                    const auto places = celestialPlaces(background);
                    const auto cosine = dot3(places.suns[0].direction, normalize3(places.bodies[0].fromPlanet));
                    if (cosine < least)
                    {
                        least = cosine;
                        best = moon.orbit.start;
                    }
                }
                moon.orbit.start = best;
                return *compiled(background).lights[1].perSunlight;
            };
            // the default day is in the middle of the year, the sun far from the node of the inclined orbit
            const auto full = lightAt(5);
            const auto eclipsed = lightAt(0);
            const auto magnitudes = -static_cast<Float>(2.5)
                * std::log10(raytracer::sky::luminanceOf(eclipsed) / raytracer::sky::luminanceOf(full));
            Assert::IsTrue(magnitudes > static_cast<Float>(9) && magnitudes < static_cast<Float>(15),
                           std::to_wstring(magnitudes).c_str(), LINE_INFO());
            const auto redness = [](const raytracer::spectral::TabulatedSpectrum& light)
            {
                return x1(light.at(Float8(static_cast<Float>(650)))) / x1(light.at(Float8(static_cast<Float>(480))));
            };
            Assert::IsTrue(redness(eclipsed) > static_cast<Float>(10) * redness(full), L"red", LINE_INFO());
            background.air = false;
            Assert::IsTrue(
                raytracer::sky::luminanceOf(*compiled(background).lights[1].perSunlight)
                < static_cast<Float>(1e-3) * raytracer::sky::luminanceOf(eclipsed), L"no air, no light", LINE_INFO()
            );
        }

        // Of two suns in line the nearer one takes the other's light, for the planet and for its moon alike; a planet
        // beyond a sun takes none
        TEST_METHOD(whatStandsNearerHidesASun)
        {
            auto background = sky();
            auto& dwarf = background.suns.emplace_back();
            dwarf.temperature = static_cast<Float>(3000);
            dwarf.radius = static_cast<Float>(300000);
            dwarf.brightness = static_cast<Float>(1e-3);
            dwarf.orbit.distance = static_cast<Float>(3e7);
            dwarf.orbit.period = static_cast<Float>(1e6);
            const auto alignedTo = [&](const Float sign)
            {
                auto best = Zero<Float>();
                auto greatest = static_cast<Float>(-2);
                for (auto step = 0; step < 36000; ++step)
                {
                    dwarf.orbit.start = static_cast<Float>(step) / static_cast<Float>(100);
                    const auto places = celestialPlaces(background);
                    const auto line = places.suns[1].direction * Float4(places.suns[1].distance)
                        - places.suns[0].direction * Float4(places.suns[0].distance);
                    const auto cosine = sign * dot3(normalize3(line), places.suns[0].direction);
                    if (cosine > greatest)
                    {
                        greatest = cosine;
                        best = dwarf.orbit.start;
                    }
                }
                return best;
            };
            // before it: by the ratio of their discs, (300000 / 1.196e8) / (695700 / 1.496e8), of the sun's light
            dwarf.orbit.start = alignedTo(NegativeOne<Float>());
            auto lights = compiled(background).lights;
            const auto places = celestialPlaces(background);
            const auto distance = places.suns[1].distance / places.suns[0].distance;
            const auto ratio = static_cast<Float>(300000.0 / 695700.0) / distance;
            Assert::AreEqual(One<Float>() - hiddenMiddle(static_cast<double>(ratio)), lights[0].uncovered,
                             static_cast<Float>(0.01), L"before it", LINE_INFO());
            Assert::AreEqual(One<Float>(), lights[1].uncovered, L"nothing before the nearer one", LINE_INFO());
            // the moon, at its quarter, sees the same
            auto& moon = background.bodies.emplace_back();
            moon.orbit.inclination = static_cast<Float>(80);
            moon.orbit.distance = static_cast<Float>(50000);
            moon.orbit.period = static_cast<Float>(1e6);
            const auto lit = luminanceOf(compiled(background).lights[2]);
            const auto start = dwarf.orbit.start;
            dwarf.orbit.start = start + static_cast<Float>(20);
            const auto alone = luminanceOf(compiled(background).lights[2]);
            dwarf.orbit.start = start;
            Assert::AreEqual(One<Float>() - ratio * ratio, lit / alone, static_cast<Float>(0.02), L"the moon's",
                             LINE_INFO());
            background.bodies.clear();
            // beyond it: hidden itself
            dwarf.orbit.start = alignedTo(One<Float>());
            lights = compiled(background).lights;
            Assert::AreEqual(One<Float>(), lights[0].uncovered, L"the first one's whole", LINE_INFO());
            Assert::AreEqual(Zero<Float>(), lights[1].uncovered, L"the farther one's gone", LINE_INFO());

            // a planet in the dwarf's place
            auto& planet = background.bodies.emplace_back();
            planet.around = OrbitCenter::Sun;
            planet.orbit = dwarf.orbit;
            planet.radius = dwarf.radius;
            background.suns.clear();
            Assert::AreEqual(One<Float>(), compiled(background).lights[0].uncovered, L"a planet beyond the sun",
                             LINE_INFO());
            planet.orbit.start += static_cast<Float>(180);
            // (before the disc that the sky's model has, somewhat smaller than the Sun's)
            const auto covering = celestialPlaces(background).bodies[0].place.angularRadius * Pi<Float>()
                / (static_cast<Float>(180) * compiled(background).lights[0].angularRadius);
            Assert::AreEqual(One<Float>() - hiddenMiddle(static_cast<double>(covering)),
                             compiled(background).lights[0].uncovered,
                             static_cast<Float>(0.01), L"and before it", LINE_INFO());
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
