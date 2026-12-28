#include "raytracing_tests.h"

#include "StubSceneShader.h"

#include <raytracing/shading/SceneShader.h>
#include <raytracing/shading/SpectralContext.h>
#include <raytracing/shading/shaders/EnvironmentShader.h>
#include <raytracing/shading/spectral/conversion.h>
#include <raytracing/shading/spectral/wavelengths.h>

#include <cmath>
#include <numbers>

namespace raytracer::test
{
    static const Float TEST_HERO = spectral::LAMBDA_MIN + spectral::LAMBDA_RANGE * Half<Float>();

    // Function-local static: the context's construction depends on statics of other translation units.
    static const SpectralContext& testSpectralContext()
    {
        static const SpectralContext context{TEST_HERO};
        return context;
    }

    static BackgroundQuery query(const Float4& dir)
    {
        return BackgroundQuery{dir, testSpectralContext()};
    }

    static Float4 toRGB(const spectral::Spectrum& s)
    {
        return spectral::xyzToDisplayRGB(spectral::spectrumToXYZ(s, spectral::makeXYZContext(TEST_HERO))).value;
    }

    TEST_CLASS (EnvironmentShaderTest)
    {
        public
        :
        TEST_METHOD(singlePixelImageProducesNonZeroSpectrum)
        {
            HDRImage image{Size2{1, 1}};
            image[0] = Float4{static_cast<Float>(0.25), Half<Float>(), static_cast<Float>(0.75), One<Float>()};
            const EnvironmentShader shader{image};
            const StubSceneShader sceneShader{};

            const auto result = shader.sample(sceneShader, query(OneY<Float4>()));
            const auto color = toRGB(result);

            Assert::IsTrue(x(color) > Zero<Float>(), L"r nonzero", LINE_INFO());
            Assert::IsTrue(y(color) > Zero<Float>(), L"g nonzero", LINE_INFO());
            Assert::IsTrue(z(color) > Zero<Float>(), L"b nonzero", LINE_INFO());
            Assert::IsTrue(z(color) > x(color), L"blue > red for (0.25, 0.5, 0.75)", LINE_INFO());
        }

        TEST_METHOD(yComponentIsIgnored)
        {
            HDRImage image{Size2{2, 2}};
            image[0] = Float4{static_cast<Float>(0.1), static_cast<Float>(0.2), static_cast<Float>(0.3), One<Float>()};
            image[1] = Float4{static_cast<Float>(0.4), Half<Float>(), static_cast<Float>(0.6), One<Float>()};
            image[2] = Float4{static_cast<Float>(0.7), static_cast<Float>(0.8), static_cast<Float>(0.9), One<Float>()};
            image[3] = Float4{One<Float>(), Zero<Float>(), Zero<Float>(), One<Float>()};
            const EnvironmentShader shader{image};
            const StubSceneShader sceneShader{};

            const auto a = toRGB(shader.sample(
                sceneShader,
                query(Float4{static_cast<Float>(0.3), NegativeOne<Float>(), static_cast<Float>(0.7), Zero<Float>()})
            ));
            const auto b = toRGB(shader.sample(
                sceneShader,
                query(Float4{static_cast<Float>(0.3), One<Float>(), static_cast<Float>(0.7), Zero<Float>()})
            ));

            Assert::AreEqual(x(a), x(b), static_cast<Float>(0.01), L"y=-1 vs y=1 r", LINE_INFO());
            Assert::AreEqual(y(a), y(b), static_cast<Float>(0.01), L"y=-1 vs y=1 g", LINE_INFO());
            Assert::AreEqual(z(a), z(b), static_cast<Float>(0.01), L"y=-1 vs y=1 b", LINE_INFO());
        }

        TEST_METHOD(latitudeLongitudeZenithShowsTheTopRow)
        {
            // Black rows with a white top row (v = 1): straight up must not wrap to the bottom row
            HDRImage image{Size2{4, 4}};
            for (auto i = Zero<ASizeT>(); i < 16; ++i)
            {
                image[i] = i < 12 ? OneW<Float4>() : One<Float4>();
            }
            const EnvironmentShader shader{image, EnvironmentProjection::LatitudeLongitude};
            const StubSceneShader sceneShader{};

            const auto up = toRGB(shader.sample(sceneShader, query(OneY<Float4>())));
            const auto down = toRGB(shader.sample(
                sceneShader, query(Float4{Zero<Float>(), NegativeOne<Float>(), Zero<Float>(), Zero<Float>()})
            ));

            Assert::IsTrue(y(up) > Half<Float>(), L"zenith white", LINE_INFO());
            Assert::AreEqual(Zero<Float>(), y(down), static_cast<Float>(1e-6), L"nadir black", LINE_INFO());
        }

        TEST_METHOD(blackBackgroundProducesZeroSpectrum)
        {
            HDRImage image{Size2{1, 1}};
            image[0] = Zero<Float4>();
            const EnvironmentShader shader{image};
            const StubSceneShader sceneShader{};

            const auto color = toRGB(shader.sample(sceneShader, query(Zero<Float4>())));

            Assert::AreEqual(Zero<Float>(), x(color), static_cast<Float>(1e-6), L"r", LINE_INFO());
            Assert::AreEqual(Zero<Float>(), y(color), static_cast<Float>(1e-6), L"g", LINE_INFO());
            Assert::AreEqual(Zero<Float>(), z(color), static_cast<Float>(1e-6), L"b", LINE_INFO());
        }

        TEST_METHOD(aTurnedEnvironmentShowsWhatTheUnturnedShowsTheOtherWay)
        {
            // a latitude-longitude image of distinct texels, turned 70 degrees about y after 30 about x: towards a
            // turned direction it shows what the unturned shows towards the direction, with the same density, and its
            // samples are the unturned ones turned (not straight up, where the image's azimuth is any and rounding
            // picks one)
            HDRImage image{Size2{8, 4}};
            for (auto i = Zero<ASizeT>(); i < 32; ++i)
            {
                const auto value = static_cast<Float>(i + 1) / static_cast<Float>(32);
                image[i] = Float4{value, One<Float>() - value, value * value, One<Float>()};
            }
            const EnvironmentShader unturned{image, EnvironmentProjection::LatitudeLongitude};
            const auto orientation = rotate(
                rotate(Identity<MFloat4x4>(), static_cast<Float>(70), OneY<Float4>()), static_cast<Float>(30),
                OneX<Float4>()
            );
            const EnvironmentShader turned{image, EnvironmentProjection::LatitudeLongitude, Half<Float>(), orientation};
            for (const auto& direction :
                 {normalize3(Float4{static_cast<Float>(0.3), static_cast<Float>(0.4), static_cast<Float>(-0.8), Zero<Float>()}),
                  normalize3(Float4{static_cast<Float>(-0.9), static_cast<Float>(-0.2), static_cast<Float>(0.1), Zero<Float>()}),
                  normalize3(Float4{static_cast<Float>(0.1), static_cast<Float>(0.95), static_cast<Float>(0.2), Zero<Float>()})})
            {
                const auto turnedDirection = orientation * direction;
                const auto expected = unturned.rgb(direction);
                const auto shown = turned.rgb(turnedDirection);
                Assert::AreEqual(x(expected), x(shown), static_cast<Float>(1e-4), L"r", LINE_INFO());
                Assert::AreEqual(y(expected), y(shown), static_cast<Float>(1e-4), L"g", LINE_INFO());
                Assert::AreEqual(z(expected), z(shown), static_cast<Float>(1e-4), L"b", LINE_INFO());
                Assert::AreEqual(
                    unturned.density(direction), turned.density(turnedDirection),
                    static_cast<Float>(1e-4) * unturned.density(direction), L"density", LINE_INFO()
                );
            }
            Float8 xiX, xiY, densities, turnedDensities;
            sequencePoints2D(sequenceOffset2D(11u), 0, xiX, xiY);
            Float3 directions[Float8::SIZE];
            Float3 turnedDirections[Float8::SIZE];
            store(unturned.sampleDirections(xiX, xiY, densities), directions);
            store(turned.sampleDirections(xiX, xiY, turnedDensities), turnedDirections);
            for (auto lane = Zero<ASizeT>(); lane < Float8::SIZE; ++lane)
            {
                const auto expected = orientation * convert<Float4>(directions[lane]);
                Assert::AreEqual(
                    Zero<Float>(), length3(expected - convert<Float4>(turnedDirections[lane])), static_cast<Float>(1e-5),
                    L"the samples turned", LINE_INFO()
                );
                Assert::AreEqual(densities[lane], turnedDensities[lane], L"their densities", LINE_INFO());
            }
            // a surface facing up under the turned image is lit as one facing the unturned direction under the other
            Assert::AreEqual(
                unturned.irradiance(transpose(orientation) * OneY<Float4>()), turned.irradiance(OneY<Float4>()),
                static_cast<Float>(1e-4), L"irradiance", LINE_INFO()
            );
        }

        TEST_METHOD(itsMeanIsTheRadianceOverAllDirections)
        {
            // a latitude-longitude image, red above and a dim blue below, with a bright green texel above: each texel
            // by its solid angle, which its row's heights give; brightened, turned, black
            HDRImage image{Size2{16, 8}};
            auto expected = Zero<Float4>();
            for (auto i = Zero<ASizeT>(); i < 128; ++i)
            {
                image[i] = i == 37 ? Float4{Zero<Float>(), static_cast<Float>(50), Zero<Float>(), Zero<Float>()}
                                   : i < 64 ? OneX<Float4>() : static_cast<Float>(0.25) * OneZ<Float4>();
            }
            // the same by many directions, spread evenly (a Fibonacci spiral)
            const EnvironmentShader shader{
                image, EnvironmentProjection::LatitudeLongitude, Half<Float>(), Identity<MFloat4x4>(), Two<Float>()
            };
            constexpr auto Count = 40000;
            for (auto i = 0; i < Count; ++i)
            {
                const auto height =
                    One<Float>() - (static_cast<Float>(i) + Half<Float>()) * Two<Float>() / static_cast<Float>(Count);
                const auto radius = std::sqrt(One<Float>() - height * height);
                const auto turn = static_cast<Float>(std::fmod(i * 2.39996322972865332, 2.0 * std::numbers::pi));
                expected += shader.rgb(
                    Float4(std::cos(turn) * radius, height, std::sin(turn) * radius, Zero<Float>())
                );
            }
            expected = expected * Float4(One<Float>() / static_cast<Float>(Count));
            const auto assertMean = [&expected](const EnvironmentShader& environment, const wchar_t* const name)
            {
                const auto mean = environment.meanRGB();
                Assert::AreEqual(x(expected), x(mean), static_cast<Float>(0.02) * x(expected), name, LINE_INFO());
                Assert::AreEqual(y(expected), y(mean), static_cast<Float>(0.02) * y(expected), name, LINE_INFO());
                Assert::AreEqual(z(expected), z(mean), static_cast<Float>(0.02) * z(expected), name, LINE_INFO());
                Assert::AreEqual(Zero<Float>(), w(mean), name, LINE_INFO());
            };
            assertMean(shader, L"brightened");
            const auto orientation = rotate(Identity<MFloat4x4>(), static_cast<Float>(70), OneX<Float4>());
            assertMean(EnvironmentShader{shader, orientation, Two<Float>()}, L"turned");
            const auto off = EnvironmentShader{shader, orientation, Zero<Float>()}.meanRGB();
            Assert::IsTrue(allTrue(off == Zero<Float4>()), L"black", LINE_INFO());
        }

        TEST_METHOD(brightnessScalesTheRadianceNotTheDensities)
        {
            HDRImage image{Size2{8, 4}};
            for (auto i = Zero<ASizeT>(); i < 32; ++i)
            {
                image[i] = i < 16 ? Float4{One<Float>(), Half<Float>(), Zero<Float>(), One<Float>()} : OneW<Float4>();
            }
            const EnvironmentShader plain{image, EnvironmentProjection::LatitudeLongitude};
            // made from the plain one: its image and sampler, brightened
            const EnvironmentShader brighter{plain, Identity<MFloat4x4>(), static_cast<Float>(3)};
            Assert::IsTrue(
                brighter.shows(image, EnvironmentProjection::LatitudeLongitude, Half<Float>()), L"the same image",
                LINE_INFO()
            );
            Assert::IsFalse(brighter.shows(image, EnvironmentProjection::MirrorBall, Half<Float>()), L"projection",
                            LINE_INFO());
            const auto down = -OneY<Float4>();
            Assert::AreEqual(
                static_cast<Float>(3) * x(plain.rgb(down)), x(brighter.rgb(down)), static_cast<Float>(1e-6), L"radiance",
                LINE_INFO()
            );
            Assert::AreEqual(plain.density(down), brighter.density(down), L"density", LINE_INFO());
            Assert::AreEqual(
                static_cast<Float>(3) * plain.irradiance(down), brighter.irradiance(down),
                static_cast<Float>(1e-5) * brighter.irradiance(down), L"irradiance", LINE_INFO()
            );
            // brightness 0: black, nothing to sample
            const EnvironmentShader off{plain, Identity<MFloat4x4>(), Zero<Float>()};
            Assert::IsFalse(plain.black(), L"bright", LINE_INFO());
            Assert::IsTrue(off.black(), L"off", LINE_INFO());
            Assert::AreEqual(Zero<Float>(), off.density(down), L"no density", LINE_INFO());
            Assert::AreEqual(Zero<Float>(), off.irradiance(down), L"no light", LINE_INFO());
        }
    };
}
