#include "raytracing_tests.h"

#include "../StubSceneShader.h"

#include <raytracing/common/float_array.h>
#include <raytracing/shading/EmitterSPD.h>
#include <raytracing/shading/LightInfo.h>
#include <raytracing/shading/SpectralContext.h>
#include <raytracing/shading/shaders/SkyShader.h>
#include <raytracing/shading/sky/air_transmittance.h>
#include <raytracing/shading/sky/airglow.h>
#include <raytracing/shading/sky/daylight_beyond.h>
#include <raytracing/shading/sky/hosek_wilkie_data.h>
#include <raytracing/shading/sky/sunlight.h>
#include <raytracing/shading/spectral/CumulativeSpectrum.h>
#include <raytracing/shading/spectral/built_in_sensor.h>
#include <raytracing/shading/spectral/conversion.h>
#include <raytracing/shading/spectral/wavelengths.h>

#include <array>
#include <cmath>
#include <memory>
#include <numbers>
#include <utility>
#include <vector>

namespace raytracer::test
{
    using sky::HosekWilkieSky;

    namespace
    {
        [[nodiscard]] Float radians(const double degrees)
        {
            return static_cast<Float>(degrees * std::numbers::pi / 180.0);
        }

        [[nodiscard]] Float4 grey(const Float value)
        {
            return zeroW(Float4(value));
        }

        // A unit direction at the elevation and the azimuth (radians: 0 towards -z, pi / 2 towards +x)
        [[nodiscard]] Float4 towards(const Float elevation, const Float azimuth)
        {
            return Float4(
                std::cos(elevation) * std::sin(azimuth), std::sin(elevation), -std::cos(elevation) * std::cos(azimuth),
                Zero<Float>()
            );
        }

        [[nodiscard]] const SpectralContext& testContext()
        {
            static const SpectralContext context{spectral::LAMBDA_MIN + Half<Float>() * spectral::LAMBDA_RANGE};
            return context;
        }

        [[nodiscard]] Float8 sampled(const SkyShader& shader, const Float4& direction)
        {
            const StubSceneShader sceneShader{};
            return shader.sample(sceneShader, BackgroundQuery{direction, testContext()}).data;
        }

        // The mean radiance of a light's disc around the elevation and the azimuth over its solid angle: rings of the
        // same solid angle, which are even in the cosine of the angle from the middle
        [[nodiscard]] Float8 discMean(
            const SpectralContext& context, const LightInfo& light, const Float elevation, const Float azimuth
        )
        {
            constexpr auto Rings = 4000;
            const auto rimCosine = std::cos(static_cast<double>(light.angularRadius()));
            auto sum = Zero<Float8>();
            for (auto ring = 0; ring < Rings; ++ring)
            {
                const auto cosine = 1.0 - (ring + 0.5) / Rings * (1.0 - rimCosine);
                // (by the sine: the cosine of a small angle has no digits for it)
                const auto angle = std::asin(std::sqrt((1.0 - cosine) * (1.0 + cosine)));
                sum += context.discRadiance(towards(elevation + static_cast<Float>(angle), azimuth)).first.data;
            }
            return sum / Float8(static_cast<Float>(Rings));
        }

        void
        assertSameLanes(const Float8& expected, const Float8& actual, const Float tolerance, const wchar_t* message)
        {
            for (auto lane = Zero<ASizeT>(); lane < 8; ++lane)
            {
                const Float value = expected[lane];
                Assert::AreEqual(
                    value, static_cast<Float>(actual[lane]), std::abs(value) * tolerance, message, LINE_INFO()
                );
            }
        }
    }

    TEST_CLASS(SkyShaderTest)
    {
    public:
        TEST_METHOD(brightnessOneShowsAHundredThousandLuxWhite)
        {
            // the illuminance of the sun and the sky on a surface facing up (the sky's part by its sampler) per
            // WhiteIlluminance, against the reference code ported to Python (CIE y-bar by Wyman et al.'s fit, the sky
            // on a grid of 96 x 192 cells): turbidity 3, a ground of 0.2
            for (const auto& [elevation, lux] : {std::pair{5.0, 6545.0 + 1866.0}, std::pair{35.0, 15617.0 + 41751.0},
                                                 std::pair{90.0, 19286.0 + 81623.0}})
            {
                const SkyShader shader(
                    radians(elevation), radians(40.0), static_cast<Float>(3), grey(static_cast<Float>(0.2)),
                    One<Float>()
                );
                const auto expected = static_cast<Float>(lux / SkyShader::WhiteIlluminance);
                Assert::AreEqual(
                    expected, shader.daylight(OneY<Float4>()) / Pi<Float>(), static_cast<Float>(0.03) * expected,
                    L"lux", LINE_INFO()
                );
                const SkyShader brighter(shader, radians(elevation), radians(40.0), Two<Float>());
                Assert::AreEqual(
                    Two<Float>() * shader.daylight(OneY<Float4>()), brighter.daylight(OneY<Float4>()),
                    static_cast<Float>(1e-5), L"twice as bright", LINE_INFO()
                );
            }
        }

        TEST_METHOD(belowTheHorizonTheSunIsOffAndTheSkyDims)
        {
            const auto ground = grey(static_cast<Float>(0.2));
            const auto turbidity = static_cast<Float>(3);
            const SkyShader sunset(Zero<Float>(), radians(40.0), turbidity, ground, One<Float>());
            const SkyShader dusk(radians(-6.0), radians(40.0), turbidity, ground, One<Float>());
            // the sunset's sky times what the twilight leaves of it by direction and band, the ground by the sky above
            const auto twilight = sky::Twilight(radians(6.0), sunset.getModel());
            const auto wavelengths = testContext().wavelengths;
            for (const auto& [height, azimuth] : {std::pair{10.0, 60.0}, std::pair{70.0, -20.0}, std::pair{2.0, 200.0}})
            {
                const auto inFrame = towards(radians(height), radians(azimuth - 40.0));
                const auto before = sunset.getModel().radiance(inFrame);
                const auto left = twilight.above(inFrame);
                assertSameLanes(
                    sky::HosekWilkieSky::spectrum({before[0] * left[0], before[1] * left[1]}, wavelengths)
                        * Float8(sky::skyExposure()),
                    sampled(dusk, towards(radians(height), radians(azimuth))), static_cast<Float>(1e-3), L"its radiance"
                );
            }
            const auto light = dusk.daylight(OneY<Float4>()) / sunset.daylight(OneY<Float4>());
            Assert::IsTrue(light > static_cast<Float>(1.0 / 400.0) && light < static_cast<Float>(1.0 / 100.0),
                           L"civil twilight's end", LINE_INFO());
            const auto down = towards(radians(-30.0), Zero<Float>());
            const auto onGround = horizontalSum(sampled(dusk, down)) / horizontalSum(sampled(sunset, down));
            Assert::IsTrue(onGround > Half<Float>() * light && onGround < Two<Float>() * light, L"the ground",
                           LINE_INFO());
            const auto sun = dusk.sun();
            Assert::IsTrue(!sun.showsDisc && sun.intensity == Zero<Float>(), L"the sun off", LINE_INFO());
            Assert::AreEqual(
                std::sin(radians(-6.0)), y(sun.direction), static_cast<Float>(1e-6), L"below the horizon", LINE_INFO()
            );
            Assert::IsTrue(sunset.sun().showsDisc, L"at the horizon still on", LINE_INFO());
            // deeper below the horizon: the same model
            const SkyShader night(dusk, radians(-20.0), radians(40.0), One<Float>());
            Assert::IsTrue(&night.getModel() == &dusk.getModel(), L"one model", LINE_INFO());
            Assert::IsTrue(
                night.daylight(OneY<Float4>()) < dusk.daylight(OneY<Float4>()) * static_cast<Float>(1e-4), L"darker",
                LINE_INFO()
            );
        }

        // By night the air glows and lights the ground, as the stars do: the shadow rays look for them too, and what
        // the sky gives a surface is what its directions hold
        TEST_METHOD(theNightLightsTheGround)
        {
            const auto ground = grey(static_cast<Float>(0.2));
            const auto turbidity = static_cast<Float>(3);
            const auto lux = [](const SkyShader& shader)
            {
                return static_cast<double>(shader.daylight(OneY<Float4>()) * ReciprocalPi<Float>())
                    * SkyShader::WhiteIlluminance;
            };
            const SkyShader dark(radians(-30.0), Zero<Float>(), turbidity, ground, One<Float>());
            SkyShader glowing(radians(-30.0), Zero<Float>(), turbidity, ground, One<Float>());
            glowing.setNight(sky::Heavens(), One<Float>());
            Assert::IsTrue(lux(dark) < 1e-5, L"nothing of the sun", LINE_INFO());
            Assert::IsTrue(lux(glowing) > 4e-4 && lux(glowing) < 1.5e-3, L"a moonless night", LINE_INFO());
            Assert::AreEqual(
                glowing.daylight(OneY<Float4>()), glowing.starlight(OneY<Float4>()),
                static_cast<Float>(0.02) * glowing.daylight(OneY<Float4>()), L"the sampler's", LINE_INFO()
            );

            const auto down = towards(radians(-40.0), One<Float>());
            const auto wavelengths = testContext().wavelengths;
            const auto seen = sampled(glowing, down);
            const auto expected = glowing.daylight(OneY<Float4>()) * static_cast<Float>(0.2) * ReciprocalPi<Float>();
            const auto luminance = glowing.nightLuminance(down);
            Assert::AreEqual(expected, luminance, static_cast<Float>(0.05) * expected, L"grey ground", LINE_INFO());
            Assert::IsTrue(allTrue(seen > Zero<Float8>()), L"it shows", LINE_INFO());
            const auto up = towards(radians(50.0), One<Float>());
            assertSameLanes(
                sampled(dark, up) + sky::airglow(y(up), turbidity, wavelengths), sampled(glowing, up),
                static_cast<Float>(1e-5), L"the glow in the sky"
            );

            // by day it is as if it weren't there, and a sky of brightness 0 is dark
            SkyShader day(radians(20.0), Zero<Float>(), turbidity, ground, One<Float>());
            const auto before = day.daylight(OneY<Float4>());
            day.setNight(sky::Heavens(), One<Float>());
            Assert::IsTrue(day.daylight(OneY<Float4>()) == before && day.nightLuminance(up) == Zero<Float>(), L"by day",
                           LINE_INFO());
            SkyShader off(radians(-30.0), Zero<Float>(), turbidity, ground, Zero<Float>());
            off.setNight(sky::Heavens(), Zero<Float>());
            Assert::AreEqual(Zero<Float>(), off.daylight(OneY<Float4>()), L"off", LINE_INFO());
        }

        TEST_METHOD(theSamplersIrradianceIsTheSkysOwn)
        {
            // the sampler's cells against the model's integral (the sun apart): their shares of the daylight
            const SkyShader shader(
                radians(30.0), Zero<Float>(), static_cast<Float>(3), grey(static_cast<Float>(0.2)), One<Float>()
            );
            const auto& model = shader.getModel();
            const auto& sky = model.skyIrradiance();
            const auto& sun = model.sunIrradiance();
            const auto share =
                HosekWilkieSky::luminanceOf(sky) / HosekWilkieSky::luminanceOf({sky[0] + sun[0], sky[1] + sun[1]});
            Assert::AreEqual(
                share, shader.irradiance(OneY<Float4>()) / shader.daylight(OneY<Float4>()), static_cast<Float>(0.01),
                L"the sky's share", LINE_INFO()
            );
            Assert::IsTrue(
                share > static_cast<Float>(0.1) && share < Half<Float>(), L"a clear sky's share", LINE_INFO()
            );
        }

        TEST_METHOD(itsMeanIsTheRadianceOfTheSkyAndTheSunOverAllDirections)
        {
            // against what the shader shows towards 2048 directions spread evenly (a Fibonacci spiral), as the renderer
            // takes it (at 16 hero wavelengths), and the sun's light spread over all directions; and by the light on
            // surfaces: their irradiance averaged over all normals is pi times the radiance averaged over all
            // directions, the sun's too
            constexpr auto Count = 2048;
            constexpr auto Heroes = 16;
            std::vector<Float4> directions;
            for (auto i = 0; i < Count; ++i)
            {
                const auto height = 1.0 - (i + 0.5) * 2.0 / Count;
                const auto turn = std::fmod(i * 2.39996322972865332, 2.0 * std::numbers::pi);
                directions.push_back(towards(static_cast<Float>(std::asin(height)), static_cast<Float>(turn)));
            }
            const auto luminance = [](const Float4& rgb)
            {
                return dot3(
                    rgb,
                    Float4(
                        static_cast<Float>(0.2126), static_cast<Float>(0.7152), static_cast<Float>(0.0722),
                        Zero<Float>()
                    )
                );
            };
            const StubSceneShader sceneShader{};
            for (const auto elevation : {5.0, 35.0, -4.0})
            {
                const SkyShader shader(
                    radians(elevation), radians(40.0), static_cast<Float>(3), grey(static_cast<Float>(0.2)),
                    Two<Float>()
                );
                auto expected = Zero<Float4>();
                for (auto step = 0; step < Heroes; ++step)
                {
                    const auto hero = spectral::LAMBDA_MIN
                        + spectral::DELTA_LAMBDA * (static_cast<Float>(step) + Half<Float>())
                            / static_cast<Float>(Heroes);
                    const SpectralContext context{hero};
                    auto sum = Zero<Float8>();
                    for (const auto& direction : directions)
                    {
                        sum += shader.sample(sceneShader, BackgroundQuery{direction, context}).data;
                    }
                    const auto spectrum = sum * Float8(One<Float>() / static_cast<Float>(Count))
                        + context.emittanceOf(shader.sun()).data
                            * Float8(One<Float>() / (static_cast<Float>(4) * Pi<Float>()));
                    const auto xyz = spectral::spectrumToXYZ(
                        spectral::Spectrum{spectrum}, spectral::makeXYZContext(hero)
                    );
                    expected += spectral::xyzToDisplayRGB(xyz).value;
                }
                expected = expected * Float4(One<Float>() / static_cast<Float>(Heroes));
                const auto mean = shader.meanRGB();
                const auto tolerance = static_cast<Float>(0.02) * luminance(expected);
                Assert::AreEqual(x(expected), x(mean), tolerance, L"red", LINE_INFO());
                Assert::AreEqual(y(expected), y(mean), tolerance, L"green", LINE_INFO());
                Assert::AreEqual(z(expected), z(mean), tolerance, L"blue", LINE_INFO());

                auto light = Zero<Float>();
                for (auto index = Zero<ASizeT>(); index < directions.size(); index += 4)
                {
                    light += shader.daylight(directions[index]);
                }
                light = light * static_cast<Float>(4) / (static_cast<Float>(Count) * Pi<Float>());
                Assert::AreEqual(light, luminance(mean), static_cast<Float>(0.02) * light, L"the light", LINE_INFO());
            }
        }

        TEST_METHOD(theAzimuthTurnsTheSkyAboutTheVertical)
        {
            const auto elevation = radians(35.0);
            const SkyShader south(
                elevation, Zero<Float>(), static_cast<Float>(4), grey(static_cast<Float>(0.3)), One<Float>()
            );
            const SkyShader east(south, elevation, Half<Float>() * Pi<Float>(), One<Float>());
            const auto sun = east.sun().direction;
            const auto expected = towards(elevation, Half<Float>() * Pi<Float>());
            for (const auto& [component, actual, wanted] :
                 {std::tuple{L"x", x(sun), x(expected)}, std::tuple{L"y", y(sun), y(expected)},
                  std::tuple{L"z", z(sun), z(expected)}})
            {
                Assert::AreEqual(wanted, actual, static_cast<Float>(1e-6), component, LINE_INFO());
            }
            // the same sky around its sun
            const auto a = sampled(south, towards(radians(20.0), radians(-60.0)));
            const auto b = sampled(east, towards(radians(20.0), radians(30.0)));
            assertSameLanes(a, b, static_cast<Float>(1e-4), L"turned with the sun");
            Assert::IsTrue(&south.getModel() == &east.getModel(), L"one model", LINE_INFO());
        }

        TEST_METHOD(theSkyIsBrightestAroundTheSunAndTheGroundEven)
        {
            const SkyShader shader(
                radians(30.0), Zero<Float>(), static_cast<Float>(3), grey(static_cast<Float>(0.3)), One<Float>()
            );
            const auto nearSun = horizontalSum(sampled(shader, towards(radians(33.0), Zero<Float>())));
            const auto opposite = horizontalSum(sampled(shader, towards(radians(33.0), Pi<Float>())));
            Assert::IsTrue(nearSun > static_cast<Float>(3) * opposite, L"circumsolar", LINE_INFO());
            const auto ground = sampled(shader, towards(radians(-20.0), radians(10.0)));
            assertSameLanes(
                ground, sampled(shader, towards(radians(-70.0), radians(200.0))), static_cast<Float>(1e-6),
                L"the ground"
            );
            Assert::IsTrue(horizontalSum(ground) > Zero<Float>(), L"a lit ground", LINE_INFO());
        }

        TEST_METHOD(theSunIsADirectionalLightOfItsSpectrum)
        {
            const SkyShader shader(
                radians(50.0), radians(120.0), static_cast<Float>(2), grey(static_cast<Float>(0.2)), Two<Float>()
            );
            const auto sun = shader.sun();
            Assert::IsTrue(sun.isDirectional() && sun.showsDisc, L"a directional light with its disc", LINE_INFO());
            Assert::AreEqual(
                static_cast<Float>(HosekWilkieSky::SolarRadius), sun.angularRadius(), L"the sun's size", LINE_INFO()
            );
            const auto wavelengths = testContext().wavelengths;
            const auto expected = shader.getModel().sunSpectrum()->at(wavelengths) * Float8(sun.intensity);
            assertSameLanes(expected, sampleEmitter(sun, wavelengths).data, static_cast<Float>(1e-6), L"its spectrum");
            // the sky's brightness: twice the factor that brightness 1 takes
            const SkyShader once(shader, radians(50.0), radians(120.0), One<Float>());
            Assert::AreEqual(
                Two<Float>() * once.sun().intensity, sun.intensity, sun.intensity * static_cast<Float>(1e-6),
                L"brightened as the sky", LINE_INFO()
            );
        }

        // To a sensor the sun's light goes on beyond the model's bands: dimmed by the air's oxygen and water, and none
        // of it far in the ultraviolet; the observer's stays as the bands have it
        TEST_METHOD(sensorsSeeTheSunBeyondTheBands)
        {
            const SkyShader shader(
                radians(50.0), Zero<Float>(), static_cast<Float>(2), grey(static_cast<Float>(0.2)), One<Float>()
            );
            const auto sun = shader.sun();
            const auto wavelengths = Float8(
                static_cast<Float>(300), static_cast<Float>(320), static_cast<Float>(560), static_cast<Float>(720),
                static_cast<Float>(760), static_cast<Float>(850), static_cast<Float>(940), static_cast<Float>(1000)
            );
            const auto silicon = spectral::builtInSensor(spectral::Sensor::Silicon);
            const auto seen = sampleEmitter(sun, wavelengths, spectral::DELTA_LAMBDA, silicon->getRange()).data;
            const auto eye = sampleEmitter(sun, wavelengths).data;
            const auto expected = eye * sky::sunBeyond(wavelengths);
            assertSameLanes(expected, seen, static_cast<Float>(1e-3) * x4(eye), L"the bands' light times the air's");
            Assert::AreEqual(x3(eye), x3(seen), x3(eye) * static_cast<Float>(1e-5), L"the same within", LINE_INFO());
            Assert::IsTrue(x1(seen) < static_cast<Float>(0.01) * x1(eye), L"ozone at 300 nm", LINE_INFO());
            Assert::IsTrue(x7(seen) < Half<Float>() * x6(seen), L"water at 940 nm", LINE_INFO());
        }

        TEST_METHOD(theSunsDiscShowsItsLightOverItsSolidAngle)
        {
            // the disc in the background against the directional light: its radiance times its solid angle
            const SkyShader shader(
                radians(40.0), radians(-30.0), static_cast<Float>(3), grey(static_cast<Float>(0.2)), One<Float>()
            );
            std::vector<std::unique_ptr<LightInfo>> lights;
            lights.push_back(std::make_unique<LightInfo>(shader.sun()));
            const SpectralContext context(spectral::LAMBDA_MIN + static_cast<Float>(17), Zero<RGBS>(), lights);
            Assert::AreEqual(One<ASizeT>(), context.discs.size(), L"one disc", LINE_INFO());
            const auto& sun = *lights.front();
            // (darker towards its rim: its mean over the solid angle)
            const auto inside =
                discMean(context, sun, radians(40.0), radians(-30.0)) * Float8(sun.angularSolidAngle());
            assertSameLanes(context.lightEmittance.front().data, inside, static_cast<Float>(5e-3), L"its light");
            const auto solidAngle = Two<Float>() * Pi<Float>() * (One<Float>() - std::cos(sun.angularRadius()));
            Assert::AreEqual(
                solidAngle, sun.angularSolidAngle(), solidAngle * static_cast<Float>(1e-3), L"solid angle", LINE_INFO()
            );
            // just beyond its rim: none
            const auto beside = towards(radians(40.0) + Two<Float>() * sun.angularRadius(), radians(-30.0));
            Assert::AreEqual(
                Zero<Float>(), horizontalSum(context.discRadiance(beside).first.data), L"beside it", LINE_INFO()
            );
            // a light without a disc shows none
            lights.front()->showsDisc = false;
            Assert::IsTrue(
                SpectralContext(spectral::LAMBDA_MIN, Zero<RGBS>(), lights).discs.empty(), L"no disc", LINE_INFO()
            );
        }

        // A measured ground's albedo per band is its mean over the band's tent (as wide as the bands lie apart):
        // a flat one's its value, a linear one's its value at the band, within [0, 1]
        TEST_METHOD(aMeasuredGroundTakesItsMeansOverTheBands)
        {
            const auto flat = spectral::CumulativeSpectrum::measured(
                static_cast<Float>(380), static_cast<Float>(400), floatArray({0.3, 0.3})
            );
            for (const auto albedo : SkyShader::groundAlbedo(flat))
            {
                Assert::AreEqual(0.3, albedo, 1e-5, L"flat", LINE_INFO());
            }
            const auto ramp = spectral::CumulativeSpectrum::measured(
                static_cast<Float>(400), static_cast<Float>(300), floatArray({0.1, 0.7})
            );
            const auto albedo = SkyShader::groundAlbedo(ramp);
            Assert::AreEqual(0.42, albedo[6], 1e-4, L"at 560 nm", LINE_INFO());
            Assert::AreEqual(0.5, albedo[7], 1e-4, L"at 600 nm", LINE_INFO());
            const auto bright = spectral::CumulativeSpectrum::measured(
                static_cast<Float>(380), static_cast<Float>(400), floatArray({1.5, 1.5})
            );
            for (const auto band : SkyShader::groundAlbedo(bright))
            {
                Assert::AreEqual(1.0, band, L"at most 1", LINE_INFO());
            }

            // the sky of that ground, and of an RGB ground by its bands
            const SkyShader shader(radians(30.0), Zero<Float>(), static_cast<Float>(3), albedo, One<Float>());
            Assert::IsTrue(shader.getModel().albedo() == albedo, L"the model's", LINE_INFO());
            Assert::IsTrue(shader.shows(radians(30.0), static_cast<Float>(3), albedo), L"shows it", LINE_INFO());
            Assert::IsFalse(
                shader.shows(radians(30.0), static_cast<Float>(3), SkyShader::groundAlbedo(flat)), L"another",
                LINE_INFO()
            );
            const SkyShader grey02(
                radians(30.0), Zero<Float>(), static_cast<Float>(3), SkyShader::groundAlbedo(grey(static_cast<Float>(0.2))),
                One<Float>()
            );
            Assert::IsTrue(
                grey02.shows(radians(30.0), static_cast<Float>(3), grey(static_cast<Float>(0.2))), L"by RGB",
                LINE_INFO()
            );
        }

        // Stars behind the air: what they send, dimmed by it, beside the sky's own light, and none below the horizon
        TEST_METHOD(starsShineThroughTheAir)
        {
            const sky::PlacedStars stars(
                std::make_shared<const sky::StarField>(5, One<Float>()), Identity<MFloat4x4>(), Two<Float>()
            );
            const auto shaderAt = [](const double elevation)
            {
                return SkyShader(
                    radians(elevation), Zero<Float>(), static_cast<Float>(3), grey(static_cast<Float>(0.2)),
                    One<Float>()
                );
            };
            const auto plain = shaderAt(-30.0);
            auto starry = shaderAt(-30.0);
            starry.setNight(sky::Heavens(stars), Zero<Float>());
            Assert::IsTrue(starry.samplesImage() && !plain.samplesImage(), L"filtered over the rays", LINE_INFO());
            const StubSceneShader sceneShader{};
            for (const auto elevation : {80.0, 40.0, 5.0})
            {
                const auto direction = towards(radians(elevation), One<Float>());
                for (const auto gathers : {false, true})
                {
                    const BackgroundQuery query{direction, testContext(), static_cast<Float>(0.01), gathers};
                    const auto expected = plain.sample(sceneShader, query).data
                        + stars.radiance(query)
                            * sky::airTransmittance(y(direction), static_cast<Float>(3), testContext().wavelengths);
                    assertSameLanes(
                        expected, starry.sample(sceneShader, query).data, static_cast<Float>(1e-5), L"at night"
                    );
                }
            }
            const auto down = towards(radians(-20.0), One<Float>());
            Assert::IsTrue(allTrue(sampled(starry, down) > Two<Float8>() * sampled(plain, down)), L"the starlit ground",
                           LINE_INFO());

            // at night they light: less than their mean, by what the air takes (their band lies along the horizon here)
            const auto light = starry.daylight(OneY<Float4>()) - plain.daylight(OneY<Float4>());
            const auto mean = stars.meanLuminance() * Pi<Float>();
            Assert::IsTrue(light > static_cast<Float>(0.2) * mean && light < mean, L"their light", LINE_INFO());
            const auto rgb = starry.meanRGB() - plain.meanRGB();
            Assert::IsTrue(
                y(rgb) > static_cast<Float>(0.1) * stars.meanLuminance()
                    && y(rgb) < Half<Float>() * stars.meanLuminance(),
                L"their mean", LINE_INFO()
            );
            Assert::IsTrue(x(rgb) > z(rgb), L"reddened", LINE_INFO());

            // by day the rays that gather the sky's light leave them out
            const auto day = shaderAt(40.0);
            auto starryDay = shaderAt(40.0);
            starryDay.setNight(sky::Heavens(stars), One<Float>());
            const BackgroundQuery query{towards(radians(60.0), One<Float>()), testContext(), Zero<Float>(), true};
            assertSameLanes(
                day.sample(sceneShader, query).data, starryDay.sample(sceneShader, query).data, Zero<Float>(), L"by day"
            );
        }

        TEST_METHOD(showsComparesTheSkysParameters)
        {
            const SkyShader shader(
                radians(30.0), Zero<Float>(), static_cast<Float>(3), grey(static_cast<Float>(0.2)), One<Float>()
            );
            Assert::IsTrue(
                shader.shows(radians(30.0), static_cast<Float>(3), grey(static_cast<Float>(0.2))), L"same", LINE_INFO()
            );
            Assert::IsFalse(
                shader.shows(radians(31.0), static_cast<Float>(3), grey(static_cast<Float>(0.2))), L"elevation",
                LINE_INFO()
            );
            Assert::IsFalse(
                shader.shows(radians(30.0), static_cast<Float>(4), grey(static_cast<Float>(0.2))), L"turbidity",
                LINE_INFO()
            );
            Assert::IsFalse(
                shader.shows(radians(30.0), static_cast<Float>(3), grey(static_cast<Float>(0.3))), L"ground",
                LINE_INFO()
            );
        }

        // Two suns: their skies add up, each about its own, and each is a directional light of its own
        TEST_METHOD(theSkiesOfSeveralSunsAddUp)
        {
            const auto ground = SkyShader::groundAlbedo(grey(static_cast<Float>(0.2)));
            const auto turbidity = static_cast<Float>(3);
            const auto cool = sky::perSunlightOf(static_cast<Float>(3800), Two<Float>());
            sky::SkyLight first{radians(20.0), radians(30.0)};
            first.hasCourse = true;
            const sky::SkyLight second{radians(8.0), radians(-80.0), static_cast<Float>(0.009), cool};
            const SkyShader one({&first, 1}, turbidity, ground, One<Float>());
            const SkyShader other({&second, 1}, turbidity, ground, One<Float>());
            const SkyShader both(std::array{first, second}, turbidity, ground, One<Float>());
            for (const auto& direction :
                 {towards(radians(60.0), radians(10.0)), towards(radians(5.0), radians(-70.0)),
                  towards(radians(25.0), radians(170.0)), towards(radians(-30.0), radians(40.0))})
            {
                assertSameLanes(
                    sampled(one, direction) + sampled(other, direction), sampled(both, direction),
                    static_cast<Float>(1e-4), L"the sum of their skies"
                );
            }
            const auto light = one.daylight(OneY<Float4>()) + other.daylight(OneY<Float4>());
            Assert::AreEqual(
                light, both.daylight(OneY<Float4>()), light * static_cast<Float>(0.01), L"their light", LINE_INFO()
            );
            const auto mean = one.meanRGB() + other.meanRGB();
            Assert::AreEqual(y(mean), y(both.meanRGB()), y(mean) * static_cast<Float>(0.03), L"the mean", LINE_INFO());
            const auto suns = both.directionalLights();
            Assert::AreEqual(Two<ASizeT>(), suns.size(), L"two suns", LINE_INFO());
            Assert::IsTrue(suns[0].showsDisc && suns[1].showsDisc, L"two discs", LINE_INFO());
            Assert::IsTrue(suns[0].ofSky && !suns[1].ofSky, L"the first one's course", LINE_INFO());
            Assert::AreEqual(
                One<Float>(), dot3(suns[1].direction, towards(radians(8.0), radians(-80.0))), static_cast<Float>(1e-6),
                L"where it stands", LINE_INFO()
            );
            assertSameLanes(
                testContext().emittanceOf(other.sun()).data, testContext().emittanceOf(suns[1]).data,
                static_cast<Float>(1e-5), L"its light"
            );
        }

        // The sampler's light is the skies' integral with several suns too
        TEST_METHOD(theSamplerKnowsEverySunsSky)
        {
            const auto ground = SkyShader::groundAlbedo(grey(static_cast<Float>(0.2)));
            const auto cool = sky::perSunlightOf(static_cast<Float>(3500), Two<Float>());
            const std::array lights{
                sky::SkyLight{radians(15.0), radians(30.0)},
                sky::SkyLight{radians(40.0), radians(-120.0), static_cast<Float>(0.009), cool}
            };
            const SkyShader shader(lights, static_cast<Float>(4), ground, One<Float>());
            // the models' own integrals, the cool sun's bands (320 nm on, 40 nm apart) by its light per the Sun's
            const HosekWilkieSky warm(lights[0].elevation, static_cast<Float>(4), ground);
            const HosekWilkieSky red(lights[1].elevation, static_cast<Float>(4), ground);
            alignas(YMM_ALIGNMENT) constexpr auto Lanes = floatArray({0, 1, 2, 3, 4, 5, 6, 7});
            const auto lanes = Float8(Lanes.data());
            const auto bandsFrom = [&](const int first)
            {
                return cool->at(Float8(static_cast<Float>(first)) + Float8(static_cast<Float>(40)) * lanes);
            };
            const auto sum = sky::skyExposure()
                * (HosekWilkieSky::luminanceOf(warm.skyIrradiance())
                   + HosekWilkieSky::luminanceOf(
                       {red.skyIrradiance()[0] * bandsFrom(320), red.skyIrradiance()[1] * bandsFrom(640)}
                   ));
            const auto light = shader.irradiance(OneY<Float4>());
            Assert::AreEqual(sum, light, sum * static_cast<Float>(0.03), L"the irradiance", LINE_INFO());
        }

        // The air before a surface takes its light and has its own: none close by, more of the blue than of the red,
        // and from far off the surface looks as the sky at the horizon
        TEST_METHOD(farSurfacesFadeIntoTheHorizon)
        {
            const SkyShader shader(
                radians(35.0), radians(40.0), static_cast<Float>(3), grey(static_cast<Float>(0.2)), One<Float>()
            );
            auto context = testContext();
            shader.giveAir(context);
            const auto from = OneY<Float4>() * Two<Float4>();
            const auto veilAt = [&](const double elevation, const double meters)
            {
                return shader.veil(
                    sky::AirPath(towards(radians(elevation), radians(150.0)), from, static_cast<Float>(meters)), context
                );
            };
            const auto closeBy = veilAt(-0.5, 30.0);
            Assert::IsTrue(
                closeBy.passed > static_cast<Float>(0.99) && closeBy.passed < One<Float>(), L"close by", LINE_INFO()
            );
            Assert::IsTrue(shader.clearDistance() > static_cast<Float>(3)
                && shader.clearDistance() < static_cast<Float>(30), L"where it begins to show", LINE_INFO());
            auto passed = closeBy.passed;
            for (const auto meters : {300.0, 3000.0, 30000.0})
            {
                const auto veil = veilAt(-0.01, meters);
                Assert::IsTrue(veil.passed < passed, L"less from farther off", LINE_INFO());
                passed = veil.passed;
                for (auto lane = One<ASizeT>(); lane < Float8::SIZE; ++lane)
                {
                    // (the wavelengths start again at the lowest after the highest)
                    const auto isRedder = context.wavelengths[lane] > context.wavelengths[lane - One<ASizeT>()];
                    Assert::IsTrue(
                        (veil.transmittance[lane] > veil.transmittance[lane - One<ASizeT>()]) == isRedder,
                        L"red more than blue", LINE_INFO()
                    );
                }
            }
            const auto horizon = sampled(shader, towards(radians(0.06), radians(150.0)));
            assertSameLanes(horizon, veilAt(-0.01, 300000.0).light.data, static_cast<Float>(0.03), L"the horizon's");
            // a mountain has no edge at the level, and high up it has the light of the sky behind it at the most
            assertSameLanes(
                veilAt(0.02, 8000.0).light.data, veilAt(-0.02, 8000.0).light.data, static_cast<Float>(0.05),
                L"the level"
            );
            const auto sky = sampled(shader, towards(radians(20.0), radians(150.0)));
            assertSameLanes(sky, veilAt(20.0, 200000.0).light.data, static_cast<Float>(0.02), L"as the sky");
            Assert::IsTrue(allTrue(veilAt(20.0, 3000.0).light.data < sky), L"less before it", LINE_INFO());
        }

        // A moon lights the night, and by day neither the sky nor a surface
        TEST_METHOD(aMoonLightsTheNight)
        {
            const auto ground = SkyShader::groundAlbedo(grey(static_cast<Float>(0.2)));
            const auto turbidity = static_cast<Float>(3);
            sky::SkyLight moon{radians(50.0), radians(100.0), static_cast<Float>(0.0045)};
            moon.perSunlight = sky::perSunlightOf(sky::SunKelvin, static_cast<Float>(1.5e-3));
            moon.isBody = true;
            const SkyShader night(
                std::array{sky::SkyLight{radians(-40.0), Zero<Float>()}, moon}, turbidity, ground, One<Float>()
            );
            const auto lights = night.directionalLights();
            Assert::IsTrue(lights[0].intensity == Zero<Float>() && !lights[0].showsDisc, L"no sun", LINE_INFO());
            Assert::IsTrue(lights[1].intensity > Zero<Float>(), L"the moon lights", LINE_INFO());
            Assert::IsTrue(!lights[1].showsDisc && lights[1].drawnByBackground, L"no disc of its own", LINE_INFO());
            // a sky as by day, by what the moon's light is per the sun's
            const SkyShader day(radians(50.0), radians(100.0), turbidity, ground, static_cast<Float>(2.25e-6));
            const auto direction = towards(radians(30.0), radians(-20.0));
            assertSameLanes(sampled(day, direction), sampled(night, direction), static_cast<Float>(1e-3), L"its sky");
            const SkyShader noon(
                std::array{sky::SkyLight{radians(40.0), Zero<Float>()}, moon}, turbidity, ground, One<Float>()
            );
            Assert::IsTrue(noon.directionalLights()[1].intensity == Zero<Float>(), L"dark by day", LINE_INFO());
            const SkyShader sun(radians(40.0), Zero<Float>(), turbidity, ground, One<Float>());
            assertSameLanes(sampled(sun, direction), sampled(noon, direction), static_cast<Float>(1e-5), L"the sun's");
        }

        // A sky without any light is black, and an eclipsed sun's half
        TEST_METHOD(aHiddenSunLightsLess)
        {
            const auto ground = SkyShader::groundAlbedo(grey(static_cast<Float>(0.2)));
            sky::SkyLight sun{radians(40.0), Zero<Float>()};
            const SkyShader whole({&sun, 1}, static_cast<Float>(3), ground, One<Float>());
            sun.uncovered = Half<Float>();
            const SkyShader half({&sun, 1}, static_cast<Float>(3), ground, One<Float>());
            sun.uncovered = Zero<Float>();
            const SkyShader none({&sun, 1}, static_cast<Float>(3), ground, One<Float>());
            const auto direction = towards(radians(30.0), radians(-20.0));
            assertSameLanes(
                sampled(whole, direction) * Half<Float8>(), sampled(half, direction), static_cast<Float>(1e-5), L"half"
            );
            Assert::AreEqual(
                Half<Float>() * whole.sun().intensity, half.sun().intensity, static_cast<Float>(1e-6), L"its light",
                LINE_INFO()
            );
            Assert::IsTrue(allTrue(sampled(none, direction) == Zero<Float8>()), L"none", LINE_INFO());
            Assert::IsTrue(none.black() && none.sun().intensity == Zero<Float>(), L"black", LINE_INFO());
        }

        // Of two suns in line the nearer one's disc shows alone, beside it the other; two at one distance add up
        TEST_METHOD(theNearerSunsDiscHidesTheOther)
        {
            std::vector<std::unique_ptr<LightInfo>> lights;
            for (const auto& [radius, distance] : {std::pair{0.01, 9.0}, std::pair{0.005, 3.0}})
            {
                auto light = std::make_unique<LightInfo>(LightInfo::d65(static_cast<Float>(distance)));
                light->direction = OneY<Float4>();
                light->setAngularRadius(static_cast<Float>(radius));
                light->showsDisc = true;
                light->discDistance = static_cast<Float>(distance);
                lights.push_back(std::move(light));
            }
            const auto wavelength = spectral::LAMBDA_MIN + static_cast<Float>(17);
            const SpectralContext context(wavelength, Zero<RGBS>(), lights);
            const auto beside = normalize3(
                Float4(static_cast<Float>(0.007), One<Float>(), Zero<Float>(), Zero<Float>())
            );
            const auto [nearer, distance] = context.discRadiance(OneY<Float4>());
            Assert::AreEqual(static_cast<Float>(3), distance, L"the near one", LINE_INFO());
            Assert::IsTrue(allTrue(nearer.data == context.discs[1].radiance.data), L"alone", LINE_INFO());
            const auto [farther, farDistance] = context.discRadiance(beside);
            Assert::AreEqual(static_cast<Float>(9), farDistance, L"the far one", LINE_INFO());
            Assert::IsTrue(allTrue(farther.data == context.discs[0].radiance.data), L"beside it", LINE_INFO());
            lights[1]->discDistance = lights[0]->discDistance;
            const SpectralContext together(wavelength, Zero<RGBS>(), lights);
            Assert::IsTrue(
                allTrue(together.discRadiance(OneY<Float4>()).first.data
                        == context.discs[0].radiance.data + context.discs[1].radiance.data),
                L"both", LINE_INFO()
            );
        }

        TEST_METHOD(theSunsDiscIsDarkerAndRedderAtItsRim)
        {
            const SkyShader shader(
                radians(40.0), radians(-30.0), static_cast<Float>(3), grey(static_cast<Float>(0.2)), One<Float>()
            );
            std::vector<std::unique_ptr<LightInfo>> lights;
            lights.push_back(std::make_unique<LightInfo>(shader.sun()));
            // lanes at 400 and 600 nm, two of the model's bands (2 and 7)
            const SpectralContext context(static_cast<Float>(400), Zero<RGBS>(), lights);
            const auto& sun = *lights.front();
            Assert::IsTrue(sun.limbDarkened, L"a sun", LINE_INFO());
            const auto mean = context.lightEmittance.front().data / Float8(sun.angularSolidAngle());
            const auto expected = [](const ASizeT band, const double mu)
            {
                auto value = 0.0;
                auto power = 1.0;
                for (const auto coefficient : sky::HosekWilkieLimbDarkening[band])
                {
                    value += coefficient * power;
                    power *= mu;
                }
                return value / HosekWilkieSky::meanLimbDarkening(band);
            };
            // at five radii: the model's polynomial over its mean
            for (const auto share : {0.0, 0.25, 0.5, 0.75, 0.95})
            {
                const auto angle = std::asin(share * std::sin(static_cast<double>(sun.angularRadius())));
                const auto seen =
                    context.discRadiance(towards(radians(40.0) + static_cast<Float>(angle), radians(-30.0)))
                        .first.data
                    / mean;
                const auto mu = std::sqrt(1.0 - share * share);
                for (const auto& [lane, band] : {std::pair{0, 2}, std::pair{4, 7}})
                {
                    const auto value = static_cast<Float>(expected(static_cast<ASizeT>(band), mu));
                    Assert::AreEqual(
                        value, static_cast<Float>(seen[static_cast<ASizeT>(lane)]),
                        value * static_cast<Float>(2e-3), L"the profile", LINE_INFO()
                    );
                }
            }
            // the middle 1.37 times the mean at 400 nm, and at the rim 12 % of the middle
            const auto middle = context.discRadiance(sun.direction).first.data / mean;
            Assert::AreEqual(static_cast<Float>(1.368), x1(middle), static_cast<Float>(2e-3), L"the middle", LINE_INFO());
            Assert::IsTrue(middle[4] < x1(middle), L"redder: less in red", LINE_INFO());
            // a sun seen from near by, 40 degrees across, keeps its light too; a disc that is no sun's stays even
            auto close = std::make_unique<LightInfo>(LightInfo::d65(One<Float>()));
            close->direction = towards(radians(40.0), radians(-30.0));
            close->setAngularRadius(radians(20.0));
            close->showsDisc = true;
            close->limbDarkened = true;
            lights.front() = std::move(close);
            const SpectralContext large(static_cast<Float>(400), Zero<RGBS>(), lights);
            const auto& nearSun = *lights.front();
            assertSameLanes(
                large.lightEmittance.front().data,
                discMean(large, nearSun, radians(40.0), radians(-30.0)) * Float8(nearSun.angularSolidAngle()),
                static_cast<Float>(5e-3), L"a large disc's light"
            );
            lights.front()->limbDarkened = false;
            const SpectralContext even(static_cast<Float>(400), Zero<RGBS>(), lights);
            const auto rim = towards(radians(40.0) + radians(19.0), radians(-30.0));
            Assert::IsTrue(
                allTrue(even.discRadiance(rim).first.data == even.discRadiance(nearSun.direction).first.data),
                L"evenly bright", LINE_INFO()
            );
        }

        // A moon stands before the sky's blue and hides the sun behind it, none below the horizon
        TEST_METHOD(aMoonBeforeTheSunHidesIt)
        {
            const auto direction = towards(radians(40.0), Zero<Float>());
            const auto moon = sky::CelestialBody(
                sky::BodyLook{}, std::make_shared<const WispNoise>(1), direction, static_cast<Float>(0.005),
                Identity<MFloat4x4>(), {{-direction, nullptr}}, One<Float>()
            );
            SkyShader shader(radians(40.0), Zero<Float>(), static_cast<Float>(3), grey(Half<Float>()), One<Float>());
            const auto blue = sampled(shader, direction);
            shader.setNight(sky::Heavens(std::nullopt, {moon}), Zero<Float>());
            const auto sunDistance = std::numeric_limits<Float>::infinity();
            Assert::AreEqual(
                Zero<Float>(), shader.passesDiscs({direction, testContext()}, sunDistance), L"the sun behind it",
                LINE_INFO()
            );
            const auto expected = blue
                + moon.view(direction, Zero<Float>(), testContext().wavelengths, testContext().upsampling).radiance
                    * sky::airTransmittance(y(direction), static_cast<Float>(3), testContext().wavelengths);
            assertSameLanes(expected, sampled(shader, direction), static_cast<Float>(1e-5), L"behind the air's light");
            Assert::IsTrue(shader.showsPoints() && shader.samplesImage(), L"the denoiser hears of it", LINE_INFO());
        }
    };
}
