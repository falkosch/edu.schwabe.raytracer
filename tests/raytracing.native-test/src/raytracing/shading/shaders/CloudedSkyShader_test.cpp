#include "raytracing_tests.h"

#include "../StubSceneShader.h"

#include <raytracing/shading/SpectralContext.h>
#include <raytracing/shading/shaders/CloudedSkyShader.h>
#include <raytracing/shading/shaders/SkyShader.h>
#include <raytracing/shading/spectral/wavelengths.h>

#include <array>
#include <cmath>
#include <memory>
#include <numbers>
#include <vector>

namespace raytracer::test
{
    namespace
    {
        [[nodiscard]] const SpectralContext& testContext()
        {
            static const SpectralContext context{spectral::LAMBDA_MIN + Half<Float>() * spectral::LAMBDA_RANGE};
            return context;
        }

        [[nodiscard]] std::unique_ptr<const SkyShader> clearSky(const double degrees, const Float brightness)
        {
            return std::make_unique<const SkyShader>(
                static_cast<Float>(degrees * std::numbers::pi / 180.0), Half<Float>(), static_cast<Float>(3),
                zeroW(Float4(static_cast<Float>(0.2))), brightness
            );
        }

        [[nodiscard]] std::shared_ptr<const sky::CloudLayer> cumulus(const Float cover)
        {
            static const auto Noises = std::make_shared<const sky::CloudNoises>(One<UInt_32>());
            sky::CloudLayerParameters parameters;
            parameters.cover = cover;
            return std::make_shared<const sky::CloudLayer>(parameters, Noises);
        }

        [[nodiscard]] Float
        sampled(const EnvironmentLight& shader, const Float4& direction, const bool gathersLight)
        {
            const StubSceneShader sceneShader{};
            return horizontalSum(
                shader.sample(
                    sceneShader,
                    BackgroundQuery{direction, testContext(), static_cast<Float>(0.004), gathersLight}
                ).data
            );
        }

        // Directions evenly spread over the sphere
        [[nodiscard]] Float4 directionOf(const int index, const int count)
        {
            const auto up = One<Float>()
                - Two<Float>() * (static_cast<Float>(index) + Half<Float>()) / static_cast<Float>(count);
            const auto level = std::sqrt(One<Float>() - up * up);
            const auto turn = static_cast<Float>(2.399963) * static_cast<Float>(index);
            return Float4(level * std::cos(turn), up, level * std::sin(turn), Zero<Float>());
        }
    }

    TEST_CLASS(CloudedSkyShaderTest)
    {
    public:
        // The rays that show the sky and those that gather its light see the same on average, the light picked by the
        // sampler is that of all directions, and the mean colour's luminance is theirs
        TEST_METHOD(allRaysSeeTheSameLight)
        {
            const CloudedSkyShader shader(
                clearSky(35.0, One<Float>()), {cumulus(static_cast<Float>(0.45))}, One<Float>()
            );
            constexpr auto Count = 40000;
            auto shown = Zero<Float>();
            auto gathered = Zero<Float>();
            for (auto index = 0; index < Count; ++index)
            {
                const auto direction = directionOf(index, Count);
                shown += sampled(shader, direction, false) / static_cast<Float>(Count);
                gathered += sampled(shader, direction, true) / static_cast<Float>(Count);
            }
            Assert::AreEqual(shown, gathered, static_cast<Float>(0.01) * shown, L"shown and gathered", LINE_INFO());

            auto picked = Zero<Float>();
            constexpr auto Side = 64;
            for (auto index = 0; index < Side * Side; ++index)
            {
                const auto xiX = (static_cast<Float>(index % Side) + Half<Float>()) / static_cast<Float>(Side);
                const auto xiY = (static_cast<Float>(index / Side) + Half<Float>()) / static_cast<Float>(Side);
                Float8 densities;
                const auto directions = shader.sampleDirections(Float8(xiX), Float8(xiY), densities);
                picked += sampled(shader, convert<Float4>(aos(directions, 0)), true) / x1(densities);
            }
            picked /= static_cast<Float>(Side * Side) * static_cast<Float>(4) * Pi<Float>();
            Assert::AreEqual(gathered, picked, static_cast<Float>(0.02) * gathered, L"picked", LINE_INFO());
        }

        // Clouds shade the sun; under an overcast sky the day and the ground are darker than under a clear one (between
        // single clouds a place may have more light than that)
        TEST_METHOD(shadesTheSunAndTheGround)
        {
            const auto clear = clearSky(50.0, One<Float>());
            const CloudedSkyShader shader(
                clearSky(50.0, One<Float>()), {cumulus(static_cast<Float>(0.6))}, static_cast<Float>(0.01)
            );
            const auto suns = shader.directionalLights();
            Assert::AreEqual(One<ASizeT>(), suns.size(), L"the sun", LINE_INFO());
            Assert::IsNotNull(suns[0].shade.get(), L"in the clouds' shade", LINE_INFO());
            Assert::AreEqual(clear->sun().intensity, suns[0].intensity, L"as bright before them", LINE_INFO());
            const auto mean = suns[0].shade->mean();
            Assert::IsTrue(mean > static_cast<Float>(0.1) && mean < static_cast<Float>(0.9), L"partly", LINE_INFO());
            // a scene of a hundred metres per unit: shade here, light there
            auto least = One<Float>();
            auto most = Zero<Float>();
            for (auto step = -30; step < 30; ++step)
            {
                const auto there = suns[0].shade->at(
                    Float4(static_cast<Float>(step), Zero<Float>(), static_cast<Float>(step / 2), One<Float>())
                );
                least = min(least, there);
                most = max(most, there);
            }
            Assert::IsTrue(
                least < static_cast<Float>(0.1) && most > static_cast<Float>(0.9), L"shade and light", LINE_INFO()
            );
            const CloudedSkyShader overcast(
                clearSky(50.0, One<Float>()), {cumulus(One<Float>())}, static_cast<Float>(0.01)
            );
            const auto day = clear->daylight(OneY<Float4>());
            Assert::IsTrue(
                overcast.daylight(OneY<Float4>()) < Half<Float>() * day
                    && overcast.daylight(OneY<Float4>()) > static_cast<Float>(0.05) * day, L"a darker day", LINE_INFO()
            );
            Assert::IsTrue(
                sampled(overcast, -OneY<Float4>(), false) < Half<Float>() * sampled(*clear, -OneY<Float4>(), false),
                L"a darker ground", LINE_INFO()
            );
            Assert::AreEqual(
                sampled(shader, -OneY<Float4>(), false), sampled(shader, -OneY<Float4>(), true), L"for all rays",
                LINE_INFO()
            );
            Assert::IsTrue(allTrue3(shader.meanRGB() > Zero<Float4>()), L"a mean colour", LINE_INFO());

            // the sun's disc behind them
            const auto towardsSun = BackgroundQuery{suns[0].direction, testContext()};
            const auto passed = shader.passesDiscs(towardsSun, One<Float>());
            Assert::AreEqual(
                suns[0].shade->at(OneW<Float4>()), passed, static_cast<Float>(0.15), L"as its light at the origin",
                LINE_INFO()
            );
        }

        // The clouds' sun is the ground's before the air took its part: by 50 degrees of elevation a quarter or so of
        // its green and red light
        TEST_METHOD(lightsTheCloudsByTheSunOfTheGround)
        {
            for (const auto brightness : {One<Float>(), static_cast<Float>(5)})
            {
                const CloudedSkyShader shader(clearSky(50.0, brightness), {cumulus(Half<Float>())}, One<Float>());
                const auto& surroundings = shader.getClouds().getSurroundings();
                Assert::AreEqual(One<ASizeT>(), surroundings.lights.size(), L"the sun", LINE_INFO());
                const auto outside = sky::HosekWilkieSky::luminanceOf(surroundings.lights[0].light);
                const auto below = sky::HosekWilkieSky::luminanceOf(shader.getClearSky().sunlightFacing(0));
                Assert::IsTrue(
                    below > static_cast<Float>(0.5) * outside && below < static_cast<Float>(0.85) * outside,
                    L"the air's part", LINE_INFO()
                );
            }
        }

        // The same clouds in the same light keep what took long to build
        TEST_METHOD(takesOverWhatStaysTheSame)
        {
            const std::vector layers{cumulus(static_cast<Float>(0.45))};
            const CloudedSkyShader first(clearSky(35.0, One<Float>()), layers, One<Float>());
            const CloudedSkyShader same(clearSky(35.0, One<Float>()), layers, One<Float>(), &first);
            const CloudedSkyShader brighter(clearSky(35.0, Two<Float>()), layers, One<Float>(), &first);
            Assert::IsTrue(&first.getClouds() == &same.getClouds(), L"kept", LINE_INFO());
            Assert::IsFalse(&first.getClouds() == &brighter.getClouds(), L"another light", LINE_INFO());
            for (auto index = 0; index < 50; ++index)
            {
                const auto direction = directionOf(index, 50);
                const auto expected = Two<Float>() * sampled(first, direction, true);
                Assert::AreEqual(
                    expected, sampled(brighter, direction, true), static_cast<Float>(1e-3) * expected,
                    L"twice as bright", LINE_INFO()
                );
            }
        }
    };
}
