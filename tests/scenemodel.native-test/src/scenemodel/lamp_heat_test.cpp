#include "scenemodel_tests.h"

#include <raytracing/shading/SpotLightGeometry.h>
#include <scenemodel/lamp_heat.h>
#include <scenemodel/light_compilation.h>

#include <string>

namespace scenemodel::test
{
    TEST_CLASS (LampHeatTest)
    {
        public
        :
        static Color blackbody(const double kelvin)
        {
            return Color::blackbody(static_cast<Float>(kelvin));
        }

        static void assertBetween(const double least, const double most, const Float value, const wchar_t* message)
        {
            Assert::IsTrue(value >= static_cast<Float>(least) && value <= static_cast<Float>(most),
                           (message + (L": " + std::to_wstring(value))).c_str(), LINE_INFO());
        }

        // The lumens per watt of lamps as they are sold: a filament's by Planck's law for the 81 % of its power that
        // it radiates (14 at 2856 K, 0.3 to 1 at a candle's 1900 K), fluorescent tubes 60 to 100, LEDs 80 to 150
        TEST_METHOD(lampsHaveTheEfficacyOfTheirKind)
        {
            using raytracer::spectral::Lamp;
            assertBetween(13, 19, lampEfficacy(Color::illuminant(ColorSpace::IlluminantA)), L"a light bulb");
            assertBetween(0.2, 1.5, lampEfficacy(blackbody(1900)), L"a flame's colour");
            // (95 lm per radiated watt, of which a filament's power has 81 %)
            assertBetween(70, 85, lampEfficacy(blackbody(6500)), L"as hot as the sun");
            assertBetween(50, 100, lampEfficacy(Color::ofLamp(Lamp::F11)), L"a fluorescent tube");
            assertBetween(80, 150, lampEfficacy(Color::ofLamp(Lamp::LED_B3)), L"an LED");
            assertBetween(130, 200, lampEfficacy(Color::ofLamp(Lamp::Sodium)), L"low pressure sodium");
            assertBetween(70, 130, lampEfficacy(Color{}), L"a white one");
            const auto blue = lampEfficacy(Color::linearSRGB(Zero<Float>(), Zero<Float>(), One<Float>()));
            const auto green = lampEfficacy(Color::linearSRGB(Zero<Float>(), One<Float>(), Zero<Float>()));
            Assert::IsTrue(green > Two<Float>() * blue, L"the eye sees green better", LINE_INFO());
        }

        // What isn't light warms the lamp, or leaves a filament as infrared
        TEST_METHOD(theRestOfThePowerIsHeat)
        {
            using raytracer::spectral::Lamp;
            const auto led = lampHeat(Color::ofLamp(Lamp::LED_B3), std::nullopt);
            const auto efficacy = lampEfficacy(Color::ofLamp(Lamp::LED_B3));
            Assert::AreEqual(static_cast<Float>(0.65), led.bodyWattsPerLumen * efficacy, static_cast<Float>(0.01),
                             L"an LED's two thirds", LINE_INFO());
            Assert::AreEqual(One<Float>(), led.infrared, static_cast<Float>(0.02), L"no infrared", LINE_INFO());
            const auto bulb = lampHeat(blackbody(2856), std::nullopt);
            Assert::AreEqual(static_cast<Float>(0.19), bulb.bodyWattsPerLumen * lampEfficacy(blackbody(2856)),
                             static_cast<Float>(0.01), L"a filament's fifth", LINE_INFO());
            assertBetween(2, 3.5, bulb.infrared, L"most of its light is infrared");
        }

        // A given efficacy: the less light per watt the more heat, a more efficient lamp stays cooler
        TEST_METHOD(theEfficacyTellsTheHeat)
        {
            const Color white;
            const auto poor = lampHeat(white, static_cast<Float>(10));
            const auto good = lampHeat(white, static_cast<Float>(150));
            Assert::IsTrue(poor.bodyWattsPerLumen > static_cast<Float>(10) * good.bodyWattsPerLumen, L"poor and good",
                           LINE_INFO());
            const auto perfect = lampHeat(white, static_cast<Float>(1e6));
            Assert::AreEqual(Zero<Float>(), perfect.bodyWattsPerLumen, L"never colder than nothing", LINE_INFO());
            const auto candle = lampHeat(blackbody(1900), static_cast<Float>(0.3));
            const auto own = lampHeat(blackbody(1900), std::nullopt);
            Assert::IsTrue(candle.infrared > own.infrared, L"a candle radiates more", LINE_INFO());
        }

        TEST_METHOD(aLampsPowerSpreadsOverItsSurface)
        {
            LightModel light;
            light.type = LightType::Sphere;
            light.brightness = One<Float>();
            const auto small = lampPower(light, One<Float>());
            Assert::IsTrue(small > Zero<Float>(), L"warmed", LINE_INFO());
            Assert::AreEqual(small / Two<Float>(), lampPower(light, Two<Float>()), static_cast<Float>(1e-4) * small,
                             L"twice the surface", LINE_INFO());
            light.brightness = Two<Float>();
            Assert::AreEqual(Two<Float>() * small, lampPower(light, One<Float>()), static_cast<Float>(1e-4) * small,
                             L"twice the light", LINE_INFO());
            Assert::AreEqual(Zero<Float>(), lampPower(light, Zero<Float>()), L"without a surface none", LINE_INFO());
        }

        // What a gel doesn't let through stays in the lamp: nothing without one or through a clear one, all of the
        // light behind a black one. A blue one takes a fifth of what a filament radiates, which is infrared for the
        // most part: that passes it, as it passes dyed film; of a daylight colour more
        TEST_METHOD(aGelsShareOfTheLightWarmsTheLamp)
        {
            LightModel light;
            light.type = LightType::Sphere;
            light.color = blackbody(2856);
            Assert::AreEqual(Zero<Float>(), fixtureShare(light), L"no fixture", LINE_INFO());
            const auto bare = lampPower(light, One<Float>());
            light.gel = Color::linearSRGB(One<Float>(), One<Float>(), One<Float>());
            Assert::AreEqual(Zero<Float>(), fixtureShare(light), static_cast<Float>(1e-3), L"a clear gel", LINE_INFO());
            light.gel = Color::linearSRGB(static_cast<Float>(0.02), static_cast<Float>(0.05), One<Float>());
            const auto blue = fixtureShare(light);
            assertBetween(0.1, 0.4, blue, L"a blue gel before a filament");
            const auto heat = lampHeat(light.color, light.efficacy);
            Assert::AreEqual(
                bare + static_cast<Float>(4) * Pi<Float>() * heat.radiatedWattsPerLumen * blue,
                lampPower(light, One<Float>()), static_cast<Float>(1e-3) * bare, L"its share of what radiates",
                LINE_INFO()
            );
            Assert::IsTrue(lampPower(light, One<Float>()) > OneHalf<Float>() * bare, L"half as much again",
                           LINE_INFO());
            auto led = light;
            led.color = Color{};
            Assert::IsTrue(fixtureShare(led) > blue + static_cast<Float>(0.1), L"of a daylight colour more",
                           LINE_INFO());
            light.gel = Color::linearSRGB(Zero<Float>(), Zero<Float>(), Zero<Float>());
            assertBetween(0.97, 1.0, fixtureShare(light), L"a black one takes all");
        }

        // A spot's black hull takes what doesn't leave through the shutter: of a point emitter's light, which falls
        // off by the cosine, the share 1 - r^2 / (r^2 + l^2); a mirror's lining gives back what it reflects
        TEST_METHOD(aSpotsHullTakesWhatDoesNotLeave)
        {
            LightModel light;
            light.type = LightType::Spot;
            light.target = Float3(Zero<Float>(), NegativeOne<Float>(), Zero<Float>());
            light.spot.emitter.radius = Zero<Float>();
            light.spot.shutter.radius = One<Float>();
            light.spot.length = One<Float>();
            auto info = raytracer::LightInfo();
            info.spot = compileSpot(light);
            Assert::AreEqual(Half<Float>(), fixtureShare(light, &info), static_cast<Float>(0.01), L"a point's half",
                             LINE_INFO());
            Assert::AreEqual(Zero<Float>(), fixtureShare(light), L"unknown without the compiled light", LINE_INFO());

            // discs of the radius 1 a distance of 1 apart see each other by the form factor (3 - sqrt(5)) / 2
            light.spot.emitter.radius = One<Float>();
            info.spot = compileSpot(light);
            Assert::AreEqual(
                static_cast<Float>(1 - 0.381966), fixtureShare(light, &info), static_cast<Float>(0.01), L"a disc's",
                LINE_INFO()
            );
            const auto black = lampPower(light, One<Float>(), &info);
            Assert::IsTrue(black > lampPower(light, One<Float>()), L"which warms it", LINE_INFO());

            light.spot.reflector = Color::linearSRGB(static_cast<Float>(0.9), static_cast<Float>(0.9), static_cast<Float>(0.9));
            info.spot = compileSpot(light);
            Assert::AreEqual(
                static_cast<Float>((1 - 0.381966) * 0.1), fixtureShare(light, &info), static_cast<Float>(0.01),
                L"a mirror's lining a tenth of it", LINE_INFO()
            );

            light.spot.reflector = std::nullopt;
            light.spot.filter = SpotFilter::Honeycomb;
            light.spot.cutoffAngle = static_cast<Float>(30);
            info.spot = compileSpot(light);
            Assert::IsTrue(fixtureShare(light, &info) > static_cast<Float>(0.75), L"a honeycomb more", LINE_INFO());
        }

        // A softbox's grid takes the light to the sides
        TEST_METHOD(aHoneycombTakesTheLightToTheSides)
        {
            const auto compiled = [](const LightModel& model)
            {
                auto info = compileLight(model);
                info.surface = compileLightSurface(model, [](const std::string&) { return nullptr; });
                return info;
            };
            LightModel light;
            light.type = LightType::Disc;
            light.honeycomb = static_cast<Float>(45);
            const auto info = compiled(light);
            // the mean of (1 - |tan u|)(1 - |tan v|) where both are above 0, over the directions by the cosine
            assertBetween(0.7, 0.9, fixtureShare(light, &info), L"a grid of 45 degrees");
            light.honeycomb = static_cast<Float>(80);
            const auto wide = compiled(light);
            Assert::IsTrue(fixtureShare(light, &wide) < fixtureShare(light, &info), L"a wide one less", LINE_INFO());
            light.honeycomb = Zero<Float>();
            const auto none = compiled(light);
            Assert::AreEqual(Zero<Float>(), fixtureShare(light, &none), L"none without", LINE_INFO());
        }

        TEST_METHOD(sunsRadiateInTheInfraredToo)
        {
            Assert::AreEqual(raytracer::LightInfo::SunInfrared, sunInfrared(Color{}), L"the sun's", LINE_INFO());
            assertBetween(1.2, 1.5, sunInfrared(blackbody(5772)), L"the same by Planck's law");
            Assert::IsTrue(sunInfrared(blackbody(3000)) > Two<Float>(), L"a cool star's", LINE_INFO());
        }

        // A tube between discs: the ends and the side
        TEST_METHOD(aHullsAreaIsItsEndsAndSide)
        {
            LightModel light;
            light.type = LightType::Spot;
            light.spot.length = Two<Float>();
            light.spot.emitter.radius = Half<Float>();
            light.spot.shutter.radius = Half<Float>();
            Assert::AreEqual(
                Pi<Float>() * static_cast<Float>(2 * 0.25 + 2 * 0.5 * 2), hullArea(compileSpot(light)),
                static_cast<Float>(0.01), L"a cylinder's", LINE_INFO()
            );
        }
    };
}
