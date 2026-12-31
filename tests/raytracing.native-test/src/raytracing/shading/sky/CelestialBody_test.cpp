#include "raytracing_tests.h"

#include <raytracing/common/float_array.h>
#include <raytracing/shading/sky/CelestialBody.h>
#include <raytracing/shading/sky/sunlight.h>
#include <raytracing/shading/spectral/wavelengths.h>

#include <cmath>
#include <limits>
#include <memory>
#include <numbers>

namespace raytracer::test
{
    using sky::BodyLook;
    using sky::CelestialBody;

    namespace
    {
        const auto MoonRadius = static_cast<Float>(0.0045);

        // An even ball of rock or gas of the grey reflectance
        [[nodiscard]] BodyLook smooth(const sky::SurfaceKind surface, const Float reflectance)
        {
            BodyLook look;
            look.surface = surface;
            look.color = zeroW(Float4(reflectance));
            look.plains = Zero<Float>();
            look.craters = Zero<Float>();
            look.bands = Zero<Float>();
            return look;
        }

        // A body straight ahead (-z), the sun at an angle from behind the eye towards +x (radians: 0 full, pi new)
        [[nodiscard]] CelestialBody bodyOf(const BodyLook& look, const Float radius, const double phase)
        {
            const auto sun = Float4(
                static_cast<Float>(std::sin(phase)), Zero<Float>(), static_cast<Float>(std::cos(phase)), Zero<Float>()
            );
            return CelestialBody(
                look, std::make_shared<const WispNoise>(look.seed), -OneZ<Float4>(), radius, Identity<MFloat4x4>(),
                {{sun, nullptr}}, One<Float>()
            );
        }

        [[nodiscard]] Float8 wavelengths()
        {
            return spectral::wavelengthsAt(spectral::LAMBDA_MIN + static_cast<Float>(20));
        }

        [[nodiscard]] CelestialBody::View seen(const CelestialBody& body, const Float4& direction, const Float spread)
        {
            return body.view(direction, spread, wavelengths(), spectral::upsamplingAt(wavelengths()));
        }

        // The direction aside of the body's middle, in its radii
        [[nodiscard]] Float4 aside(const Float right, const Float up, const Float radius = MoonRadius)
        {
            return normalize3(Float4(right * radius, up * radius, NegativeOne<Float>(), Zero<Float>()));
        }

        [[nodiscard]] Float lightOf(const CelestialBody& body)
        {
            return x1(body.perSunlight()->at(Float8(static_cast<Float>(550))));
        }
    }

    TEST_CLASS(CelestialBodyTest)
    {
    public:
        // The Moon as thermal cameras have measured it: 390 K under the sun, some 100 K at night, and in between by the
        // sun's angle
        TEST_METHOD(theMoonsHeat)
        {
            const auto look = smooth(sky::SurfaceKind::Rock, static_cast<Float>(0.16));
            const auto full = bodyOf(look, MoonRadius, 0.0);
            const auto middle = full.heat(-OneZ<Float4>(), Zero<Float>());
            Assert::AreEqual(static_cast<Float>(388), middle.surface, static_cast<Float>(6), L"noon", LINE_INFO());
            Assert::AreEqual(Zero<Float>(), middle.passed, L"nothing passes", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(0.95), middle.surfaceShare, static_cast<Float>(1e-4), L"grey",
                             LINE_INFO());
            const auto aslant = full.heat(aside(static_cast<Float>(0.8), Zero<Float>()), Zero<Float>());
            Assert::AreEqual(
                middle.surface * std::pow(static_cast<Float>(0.6), static_cast<Float>(0.25)), aslant.surface,
                static_cast<Float>(3), L"the sun 37 degrees high", LINE_INFO()
            );
            const auto night = bodyOf(look, MoonRadius, std::numbers::pi).heat(-OneZ<Float4>(), Zero<Float>());
            Assert::IsTrue(
                night.surface > static_cast<Float>(85) && night.surface < static_cast<Float>(115), L"midnight",
                LINE_INFO()
            );
            const auto past = full.heat(aside(static_cast<Float>(1.5), Zero<Float>()), Zero<Float>());
            Assert::IsTrue(past.passed == One<Float>() && past.surfaceShare == Zero<Float>(), L"beside it",
                           LINE_INFO());

            // a pixel ten times as wide has a hundredth of it
            const auto small = full.heat(-OneZ<Float4>(), static_cast<Float>(10) * MoonRadius);
            Assert::AreEqual(static_cast<Float>(0.0095), small.surfaceShare, static_cast<Float>(1e-4), L"a dot",
                             LINE_INFO());
        }

        // What goes in comes out: the faster it turns the less day and night differ, and all of it sends out the same;
        // one that turns the same side to its sun has none at all on the other; a ball of gas is as warm all over
        TEST_METHOD(itsHeatIsWhatItTakesIn)
        {
            const auto look = smooth(sky::SurfaceKind::Rock, static_cast<Float>(0.3));
            const auto turning = [&](const BodyLook& of, const Float days, const Float phase)
            {
                const auto sun = Float4(std::sin(phase), Zero<Float>(), std::cos(phase), Zero<Float>());
                return CelestialBody(
                    of, std::make_shared<const WispNoise>(of.seed), -OneZ<Float4>(), MoonRadius,
                    Identity<MFloat4x4>(), {{sun, nullptr}}, One<Float>(), One<Float>(), days
                );
            };
            const auto even = std::pow(
                static_cast<Float>(1361 * 0.25 * (1.0 - 0.21) / 0.95 / 5.670374e-8), static_cast<Float>(0.25)
            );
            auto before = Zero<Float>();
            for (const auto days : floatArray({1000.0, 27.0, 1.0, 1e-4}))
            {
                // the day's side, seen in rings of the same area about the point below the sun
                const auto day = turning(look, days, Zero<Float>());
                constexpr auto Rings = 64;
                const auto fourth = [](const Float value) { return value * value * value * value; };
                const auto night = turning(look, days, Pi<Float>()).heat(-OneZ<Float4>(), Zero<Float>()).surface;
                auto sum = Half<Float>() * fourth(night);
                for (auto ring = 0; ring < Rings; ++ring)
                {
                    const auto height = (static_cast<Float>(ring) + Half<Float>()) / static_cast<Float>(Rings);
                    const auto across = std::sqrt(One<Float>() - height * height);
                    sum += Half<Float>() / static_cast<Float>(Rings)
                        * fourth(day.heat(aside(across, Zero<Float>()), Zero<Float>()).surface);
                }
                Assert::AreEqual(even, std::pow(sum, static_cast<Float>(0.25)), static_cast<Float>(1.5), L"in balance",
                                 LINE_INFO());
                Assert::IsTrue(night > before, L"warmer nights", LINE_INFO());
                before = night;
            }
            Assert::AreEqual(even, before, One<Float>(), L"no night at all", LINE_INFO());
            Assert::AreEqual(
                Zero<Float>(),
                turning(look, std::numeric_limits<Float>::infinity(), Pi<Float>())
                    .heat(-OneZ<Float4>(), Zero<Float>()).surface,
                L"never day", LINE_INFO()
            );
            const auto clouds = smooth(sky::SurfaceKind::Gas, static_cast<Float>(0.3));
            Assert::AreEqual(
                turning(clouds, One<Float>(), Zero<Float>()).heat(-OneZ<Float4>(), Zero<Float>()).surface,
                turning(clouds, One<Float>(), Pi<Float>()).heat(-OneZ<Float4>(), Zero<Float>()).surface,
                static_cast<Float>(1e-2), L"as warm at night", LINE_INFO()
            );
        }

        // Full: rock as bright as a white screen times its geometric albedo, clouds two thirds of theirs (Lambert)
        TEST_METHOD(aFullDiscsLight)
        {
            const auto disc = MoonRadius * MoonRadius;
            const auto reflectance = static_cast<Float>(0.12);
            const auto rock = lightOf(bodyOf(smooth(sky::SurfaceKind::Rock, reflectance), MoonRadius, 0.0));
            Assert::AreEqual(One<Float>(), rock / (disc * reflectance), static_cast<Float>(0.08), L"rock", LINE_INFO());
            const auto gas = lightOf(bodyOf(smooth(sky::SurfaceKind::Gas, Half<Float>()), MoonRadius, 0.0));
            Assert::AreEqual(
                static_cast<Float>(1.0 / 3.0), gas / disc, static_cast<Float>(0.01), L"clouds", LINE_INFO()
            );
        }

        // Half: a thirteenth of the full disc's light for rock (the Moon's quarter: about a twelfth), one per pi for
        // clouds; and nothing with the sun behind it
        TEST_METHOD(aPhasesLight)
        {
            constexpr auto Quarter = std::numbers::pi / 2.0;
            const auto rockLook = smooth(sky::SurfaceKind::Rock, static_cast<Float>(0.12));
            const auto rock =
                lightOf(bodyOf(rockLook, MoonRadius, Quarter)) / lightOf(bodyOf(rockLook, MoonRadius, 0.0));
            Assert::AreEqual(static_cast<Float>(0.0768), rock, static_cast<Float>(0.01), L"rock", LINE_INFO());
            const auto gasLook = smooth(sky::SurfaceKind::Gas, Half<Float>());
            const auto gas = lightOf(bodyOf(gasLook, MoonRadius, Quarter)) / lightOf(bodyOf(gasLook, MoonRadius, 0.0));
            Assert::AreEqual(ReciprocalPi<Float>(), gas, static_cast<Float>(0.01), L"clouds", LINE_INFO());
            const auto dark = lightOf(bodyOf(rockLook, MoonRadius, std::numbers::pi));
            Assert::IsTrue(dark < static_cast<Float>(1e-10), L"new", LINE_INFO());
        }

        TEST_METHOD(itsBrightSideFacesTheSun)
        {
            const auto moon = bodyOf(smooth(sky::SurfaceKind::Rock, Half<Float>()), MoonRadius, std::numbers::pi / 2.0);
            const auto bright = seen(moon, aside(Half<Float>(), Zero<Float>()), Zero<Float>());
            const auto dark = seen(moon, aside(-Half<Float>(), Zero<Float>()), Zero<Float>());
            Assert::IsTrue(allTrue(bright.radiance > Zero<Float8>()), L"the sun's side", LINE_INFO());
            Assert::IsTrue(allTrue(dark.radiance == Zero<Float8>()), L"the other", LINE_INFO());
            Assert::AreEqual(Zero<Float>(), dark.passed, L"it hides what is behind it", LINE_INFO());
        }

        // A ball between it and the sun throws its shadow there, and takes its light by the share of the disc
        TEST_METHOD(anotherBodysShadow)
        {
            const auto look = smooth(sky::SurfaceKind::Gas, Half<Float>());
            const auto eclipsed = [&](const Float radius)
            {
                const auto sun = OneZ<Float4>();
                const auto away = static_cast<Float>(50);
                return CelestialBody(
                    look, std::make_shared<const WispNoise>(look.seed), -OneZ<Float4>(), MoonRadius,
                    Identity<MFloat4x4>(),
                    {{sun, nullptr, static_cast<Float>(1e-4), {{sun * Float4(away), radius}}}}, One<Float>()
                );
            };
            const auto free = bodyOf(look, MoonRadius, 0.0);
            const auto half = eclipsed(Half<Float>());
            const auto beside = aside(static_cast<Float>(0.7), Zero<Float>());
            Assert::IsTrue(allTrue(seen(half, -OneZ<Float4>(), Zero<Float>()).radiance == Zero<Float8>()), L"in it",
                           LINE_INFO());
            Assert::IsTrue(
                allTrue(seen(half, beside, Zero<Float>()).radiance == seen(free, beside, Zero<Float>()).radiance),
                L"beside it", LINE_INFO()
            );
            // (a Lambertian ball seen full sends 1 - (1 - r^2)^(3/2) of its light from within the radius r)
            Assert::AreEqual(
                static_cast<Float>(0.6495), lightOf(half) / lightOf(free), static_cast<Float>(0.01), L"its light",
                LINE_INFO()
            );
            Assert::AreEqual(Zero<Float>(), lightOf(eclipsed(Two<Float>())), L"all of it", LINE_INFO());
        }

        TEST_METHOD(itHidesWhatIsBehindIt)
        {
            const auto moon = bodyOf(BodyLook{}, MoonRadius, 0.5);
            const auto spread = static_cast<Float>(1e-4);
            const auto passes = [&](const Float right) { return moon.passes(aside(right, Zero<Float>()), spread); };
            Assert::AreEqual(Zero<Float>(), passes(static_cast<Float>(0.9)), L"within", LINE_INFO());
            Assert::AreEqual(Half<Float>(), passes(One<Float>()), static_cast<Float>(0.03), L"at its edge",
                             LINE_INFO());
            Assert::AreEqual(One<Float>(), passes(static_cast<Float>(1.1)), L"beside it", LINE_INFO());
            Assert::AreEqual(One<Float>(), moon.passes(OneZ<Float4>(), spread), L"behind the eye", LINE_INFO());
        }

        // A planet smaller than a pixel keeps its light: the sum over the rays about it is that of its disc
        TEST_METHOD(aSmallOnesLightIsKept)
        {
            const auto radius = static_cast<Float>(1e-4);
            const auto planet = bodyOf(smooth(sky::SurfaceKind::Gas, Half<Float>()), radius, 0.7);
            const auto spread = static_cast<Float>(2e-3);
            constexpr auto Steps = 24;
            const auto step = static_cast<Float>(3) * spread / static_cast<Float>(Steps);
            auto sum = Zero<Float8>();
            for (auto row = 0; row < Steps; ++row)
            {
                for (auto column = 0; column < Steps; ++column)
                {
                    const auto placeOf = [&](const int index)
                    {
                        return (static_cast<Float>(index) + Half<Float>() - static_cast<Float>(Steps / 2)) * step;
                    };
                    sum += seen(planet, aside(placeOf(column), placeOf(row), One<Float>()), spread).radiance
                        * Float8(step * step);
                }
            }
            const auto expected = planet.perSunlight()->at(wavelengths()) * sky::sunlight(wavelengths());
            for (auto lane = Zero<ASizeT>(); lane < Float8::SIZE; ++lane)
            {
                Assert::AreEqual(One<Float>(), sum[lane] / expected[lane], static_cast<Float>(0.05), L"its light",
                                 LINE_INFO());
            }
            const auto through = seen(planet, planet.getDirection(), spread).passed;
            Assert::AreEqual(
                One<Float>() - radius / spread * (radius / spread), through, static_cast<Float>(1e-5),
                L"it hides as little as it is large", LINE_INFO()
            );
        }

        // The seed makes the surface, and details too small for the ray are gone
        TEST_METHOD(itsSurfaceComesFromItsSeed)
        {
            for (const auto kind : {sky::SurfaceKind::Rock, sky::SurfaceKind::Gas})
            {
                BodyLook look;
                look.surface = kind;
                const auto one = bodyOf(look, MoonRadius, 0.6);
                const auto same = bodyOf(look, MoonRadius, 0.6);
                look.seed = 2;
                const auto other = bodyOf(look, MoonRadius, 0.6);
                auto different = 0;
                for (auto index = 0; index < 16; ++index)
                {
                    const auto direction = aside(
                        static_cast<Float>(0.1 * (index % 4) - 0.1), static_cast<Float>(0.15 * (index / 4) - 0.2)
                    );
                    const auto light = seen(one, direction, Zero<Float>()).radiance;
                    Assert::IsTrue(
                        allTrue(light == seen(same, direction, Zero<Float>()).radiance), L"the same", LINE_INFO()
                    );
                    Assert::IsTrue(
                        allTrue((light >= Zero<Float8>()) & (light < sky::sunlight(wavelengths()))), L"in range",
                        LINE_INFO()
                    );
                    different += anyTrue(light != seen(other, direction, Zero<Float>()).radiance) ? 1 : 0;
                }
                Assert::IsTrue(different > 12, L"another seed", LINE_INFO());
            }
        }

        // Rings: they reach beyond the ball, let some light pass, and lie in its shadow behind it
        TEST_METHOD(itsRings)
        {
            auto look = smooth(sky::SurfaceKind::Gas, Half<Float>());
            look.rings.emplace();
            const auto pole = normalize3(Float4(Zero<Float>(), One<Float>(), Half<Float>(), Zero<Float>()));
            const auto side = OneX<Float4>();
            const auto axes = transpose(MFloat4x4(side, pole, zeroW(cross3(side, pole)), OneW<Float4>()));
            const auto planetUnder = [&](const Float4& sun)
            {
                return CelestialBody(
                    look, std::make_shared<const WispNoise>(look.seed), -OneZ<Float4>(), MoonRadius, axes,
                    {{normalize3(sun), nullptr}}, One<Float>()
                );
            };
            const auto lit = planetUnder(Float4(static_cast<Float>(0.3), Half<Float>(), One<Float>(), Zero<Float>()));
            Assert::AreEqual(look.rings->outer, lit.getReach(), L"their reach", LINE_INFO());
            auto shown = 0;
            auto passed = Zero<Float>();
            constexpr auto Places = 20;
            for (auto index = 0; index < Places; ++index)
            {
                const auto radius = static_cast<Float>(1.3 + 0.9 * index / Places);
                const auto view = seen(lit, aside(radius, Zero<Float>()), Zero<Float>());
                shown += allTrue(view.radiance > Zero<Float8>()) ? 1 : 0;
                passed += view.passed / static_cast<Float>(Places);
            }
            Assert::IsTrue(shown > Places / 2, L"rings beside the ball", LINE_INFO());
            Assert::IsTrue(passed > static_cast<Float>(0.02) && passed < static_cast<Float>(0.98), L"thin",
                           LINE_INFO());
            const auto beyond = seen(lit, aside(static_cast<Float>(2.4), Zero<Float>()), Zero<Float>());
            Assert::AreEqual(One<Float>(), beyond.passed, L"nothing beyond them", LINE_INFO());

            // the sun from the right, a little above the rings' plane: the shadow falls to the left
            const auto fromRight = planetUnder(side + pole * Float4(static_cast<Float>(0.2)));
            auto left = Zero<Float>();
            auto right = Zero<Float>();
            for (auto index = 0; index < Places; ++index)
            {
                const auto radius = static_cast<Float>(1.3 + 0.9 * index / Places);
                left += horizontalSum(seen(fromRight, aside(-radius, Zero<Float>()), Zero<Float>()).radiance);
                right += horizontalSum(seen(fromRight, aside(radius, Zero<Float>()), Zero<Float>()).radiance);
            }
            Assert::IsTrue(right > Zero<Float>() && left < right * static_cast<Float>(0.05), L"the shadow",
                           LINE_INFO());
        }
    };
}
