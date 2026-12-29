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

        // The lumens per watt of lamps as they are sold: a filament's by Planck's law (17 at 2856 K, 0.3 to 1 at a
        // candle's 1900 K), fluorescent tubes 60 to 100, LEDs 80 to 150
        TEST_METHOD(lampsHaveTheEfficacyOfTheirKind)
        {
            using raytracer::spectral::Lamp;
            assertBetween(13, 19, lampEfficacy(Color::illuminant(ColorSpace::IlluminantA)), L"a light bulb");
            assertBetween(0.2, 1.5, lampEfficacy(blackbody(1900)), L"a flame's colour");
            assertBetween(80, 100, lampEfficacy(blackbody(6500)), L"as hot as the sun");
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
