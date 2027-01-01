#include "raytracing_tests.h"

#include <raytracing/RaytraceConfiguration.h>
#include <raytracing/common/RefractionIndices.h>
#include <raytracing/common/StatisticsCookie.h>
#include <raytracing/geometry/forms/Box.h>
#include <raytracing/geometry/forms/Sphere.h>
#include <raytracing/geometry/forms/TriangularPrism.h>
#include <raytracing/scene/Scene.h>
#include <raytracing/shading/LightInfo.h>
#include <raytracing/shading/SpectralContext.h>
#include <raytracing/shading/caustics/trace_caustics.h>
#include <raytracing/shading/spectral/wavelengths.h>

#include <atomic>
#include <limits>
#include <memory>
#include <vector>

namespace raytracer::test
{
    TEST_CLASS(TraceCausticsTest)
    {
        static constexpr auto ScreenZ = static_cast<Float>(3);

        [[nodiscard]] static std::unique_ptr<SceneObject> object(
            std::unique_ptr<Form> form, const Float4& diffusion, const Float4& transmittance, const Float index
        )
        {
            auto object = std::make_unique<SceneObject>("object");
            object->setForm(std::move(form));
            const auto channel = [](const Float4& value)
            {
                return std::make_unique<Resources::ConstMaterialShader>(value);
            };
            object->setDiffusionShader(channel(diffusion));
            object->setReflectanceShader(channel(index > One<Float>() ? zeroW(One<Float4>()) : Zero<Float4>()));
            object->setSpecularShader(channel(Zero<Float4>()));
            object->setRoughnessShader(channel(Zero<Float4>()));
            object->setEmittanceShader(channel(Zero<Float4>()));
            object->setTransmittanceShader(channel(transmittance));
            object->setRefractionEtaShader(channel(RefractionIndices::refractionEta(RefractionIndices::Vacuum, index)));
            return object;
        }

        [[nodiscard]] static std::unique_ptr<SceneObject> whiteBox()
        {
            return object(
                std::make_unique<Box>(), zeroW(One<Float4>()), Zero<Float4>(), RefractionIndices::Vacuum
            );
        }

        // A prism of crown glass in the light of a small sun that passes it at the least deviation, on along +z to a
        // screen at z = 3: light that is bent more goes on to larger x
        [[nodiscard]] static std::unique_ptr<Scene> prismScene(const spectral::Dispersion& dispersion)
        {
            auto scene = std::make_unique<Scene>();
            auto prism = object(
                std::make_unique<TriangularPrism>(), Zero<Float4>(), zeroW(Float4(static_cast<Float>(1e6))),
                spectral::Dispersion::indexOf(spectral::Glass::BK7)
            );
            prism->scale(Float3(static_cast<Float>(0.3), One<Float>(), static_cast<Float>(0.3)));
            prism->rotate(Float3(Zero<Float>(), static_cast<Float>(70.68), Zero<Float>()));
            prism->translate(Float3(static_cast<Float>(0.11375), Zero<Float>(), Zero<Float>()));
            prism->setDispersion(dispersion);
            scene->getSceneObjects().push_back(std::move(prism));
            auto screen = whiteBox();
            screen->scale(Float3(static_cast<Float>(4), static_cast<Float>(4), static_cast<Float>(0.01)));
            screen->translate(Float3(Zero<Float>(), Zero<Float>(), ScreenZ + static_cast<Float>(0.01)));
            scene->getSceneObjects().push_back(std::move(screen));
            scene->buildSceneGraph();
            auto light = std::make_unique<LightInfo>();
            light->direction = normalize3(
                Float4(static_cast<Float>(0.6239), Zero<Float>(), static_cast<Float>(-0.7815), Zero<Float>())
            );
            light->emittance = One<RGBS>();
            light->setAngularRadius(static_cast<Float>(0.002));
            scene->getLights().push_back(std::move(light));
            return scene;
        }

        struct Caustics
        {
            std::vector<SpectralContext> contexts;
            std::unique_ptr<CausticMap> map;
        };

        [[nodiscard]] static Caustics trace(Scene& scene, const ASizeT photons)
        {
            constexpr auto Contexts = ASizeT{8};
            auto caustics = Caustics();
            for (auto i = Zero<ASizeT>(); i < Contexts; ++i)
            {
                const auto stratum = (static_cast<Float>(i) + Half<Float>()) / static_cast<Float>(Contexts);
                caustics.contexts.push_back(scene.createSpectralContext(
                    spectral::LAMBDA_MIN + stratum * spectral::DELTA_LAMBDA,
                    spectral::DELTA_LAMBDA * static_cast<Float>(0.25)
                ));
            }
            auto configuration = RaytraceConfiguration();
            configuration.sceneShader = &scene;
            configuration.cullingOrientation = -1;
            configuration.maxTraceDepth = 8;
            configuration.maxDistance = static_cast<Float>(100);
            configuration.causticPhotons = photons;
            auto statistics = StatisticsCookie();
            caustics.map = traceCaustics(
                configuration, caustics.contexts, Float4(Zero<Float>(), Zero<Float>(), -One<Float>(), One<Float>()),
                static_cast<Float>(1e-4), [] { return false; }, statistics
            );
            return caustics;
        }

        // Per lane of the contexts, where along x its light falls on the screen, on average
        [[nodiscard]] static std::vector<double> meanPlaces(const Caustics& caustics)
        {
            auto sums = std::vector<double>(spectral::SPECTRAL_SAMPLES);
            auto places = std::vector<double>(spectral::SPECTRAL_SAMPLES);
            constexpr auto Steps = 400;
            for (auto step = 0; step < Steps; ++step)
            {
                const auto place = -1.0 + 2.0 * (static_cast<double>(step) + 0.5) / static_cast<double>(Steps);
                const auto point = Float4(static_cast<Float>(place), Zero<Float>(), ScreenZ, One<Float>());
                for (const auto& context : caustics.contexts)
                {
                    const auto light = caustics.map->lightAt(context, point, -OneZ<Float4>(), false);
                    for (auto lane = Zero<ASizeT>(); lane < spectral::SPECTRAL_SAMPLES; ++lane)
                    {
                        const auto value = static_cast<double>(light.irradiance.data[lane]);
                        sums[lane] += value;
                        places[lane] += value * place;
                    }
                }
            }
            for (auto lane = Zero<ASizeT>(); lane < spectral::SPECTRAL_SAMPLES; ++lane)
            {
                places[lane] /= sums[lane];
            }
            return places;
        }

    public:
        TEST_METHOD(aPrismThrowsARainbow)
        {
            // Without dispersion every wavelength goes the d line's way, to x = 0; with an Abbe number of 8 the violet
            // end is bent the most. (dn = 0.065 between the F and C lines turns light by dn 2 sin(30) / cos(49.3), 0.1)
            auto plain = prismScene(spectral::Dispersion());
            const auto together = meanPlaces(trace(*plain, 65536));
            auto flint = prismScene(spectral::Dispersion::abbe(static_cast<Float>(8)));
            const auto apart = meanPlaces(trace(*flint, 65536));
            for (auto lane = Zero<ASizeT>(); lane < spectral::SPECTRAL_SAMPLES; ++lane)
            {
                Assert::AreEqual(0.0, together[lane], 0.05, L"the d line's way", LINE_INFO());
                if (lane > Zero<ASizeT>())
                {
                    Assert::IsTrue(
                        apart[lane] < apart[lane - One<ASizeT>()], L"longer waves are bent less", LINE_INFO()
                    );
                }
            }
            // the lanes of 480 to 530 nm and 630 to 680 nm
            Assert::AreEqual(0.24, apart[2] - apart[5], 0.05, L"blue-green and red", LINE_INFO());
        }

        TEST_METHOD(theContextsPhotonsComeFromAllOfTheGlass)
        {
            // Each context's light falls on the screen as the others' does, but for its wavelengths: with the contexts
            // by the photons' numbers in turn, each had an eighth of the prism of its own, and its dispersed light a
            // band of the screen
            auto flint = prismScene(spectral::Dispersion::abbe(static_cast<Float>(8)));
            const auto caustics = trace(*flint, 65536);
            constexpr auto Steps = 100;
            for (const auto& context : caustics.contexts)
            {
                auto sum = 0.0;
                auto across = 0.0;
                auto squares = 0.0;
                for (auto row = 0; row < Steps; ++row)
                {
                    const auto y = 1.2 * (2.0 * (row + 0.5) / Steps - 1.0);
                    for (auto column = 0; column < Steps; ++column)
                    {
                        const auto x = 2.0 * (column + 0.5) / Steps - 1.0;
                        const auto point = Float4(static_cast<Float>(x), static_cast<Float>(y), ScreenZ, One<Float>());
                        const auto light = static_cast<double>(horizontalSum(
                            caustics.map->lightAt(context, point, -OneZ<Float4>(), false).irradiance.data
                        ));
                        sum += light;
                        across += light * y;
                        squares += light * y * y;
                    }
                }
                // (the prism reaches from -1 to 1 along y)
                Assert::AreEqual(0.0, across / sum, 0.03, L"from both halves", LINE_INFO());
                Assert::AreEqual(1.0 / 3.0, squares / sum, 0.03, L"evenly", LINE_INFO());
            }
        }

        // A ball of clear glass in a block of tinted air (an index of 1, so the block bends nothing), in a sun's light
        // along +z, before a screen: all the light that the ball throws on the screen
        [[nodiscard]] static double lightThroughBallIn(const Float blockAbsorptionLength)
        {
            auto scene = Scene();
            auto ball = object(
                std::make_unique<Sphere>(), Zero<Float4>(), zeroW(Float4(static_cast<Float>(1e6))),
                static_cast<Float>(1.5)
            );
            ball->scale(Float3(static_cast<Float>(0.3)));
            scene.getSceneObjects().push_back(std::move(ball));
            scene.getSceneObjects().push_back(object(
                std::make_unique<Box>(), Zero<Float4>(), zeroW(Float4(blockAbsorptionLength)), RefractionIndices::Vacuum
            ));
            auto screen = whiteBox();
            screen->scale(Float3(static_cast<Float>(4), static_cast<Float>(4), static_cast<Float>(0.01)));
            screen->translate(Float3(Zero<Float>(), Zero<Float>(), ScreenZ + static_cast<Float>(0.01)));
            scene.getSceneObjects().push_back(std::move(screen));
            scene.buildSceneGraph();
            auto light = std::make_unique<LightInfo>();
            light->direction = -OneZ<Float4>();
            light->emittance = One<RGBS>();
            light->setAngularRadius(static_cast<Float>(0.002));
            scene.getLights().push_back(std::move(light));
            const auto caustics = trace(scene, 65536);
            if (!caustics.map)
            {
                return 0.0;
            }
            auto sum = 0.0;
            constexpr auto Steps = 80;
            for (auto row = 0; row < Steps; ++row)
            {
                for (auto column = 0; column < Steps; ++column)
                {
                    const auto point = Float4(
                        static_cast<Float>(4.0 * (column + 0.5) / Steps - 2.0),
                        static_cast<Float>(4.0 * (row + 0.5) / Steps - 2.0), ScreenZ, One<Float>()
                    );
                    for (const auto& context : caustics.contexts)
                    {
                        sum += static_cast<double>(horizontalSum(
                            caustics.map->lightAt(context, point, -OneZ<Float4>(), false).irradiance.data
                        ));
                    }
                }
            }
            return sum;
        }

        TEST_METHOD(glassAroundGlassAbsorbsBehindTheInnerOneToo)
        {
            // The block reaches from z = -1 to 1, the ball to 0.3: the light is 0.7 deep in the block before the
            // ball and 0.7 behind it, a little more by the angle at which it leaves the ball, and with an absorption
            // length of 0.5 at most exp(-2.8) = 0.061 of it is left, 0.045 by the angles. Inside the ball it is in the
            // ball's clear glass, not in the block. (A photon that counted as outside once it left the ball lost
            // only what 0.7 take, 0.25; one that was in the block all the way what 2 take, 0.018)
            const auto clear = lightThroughBallIn(static_cast<Float>(1e6));
            const auto tinted = lightThroughBallIn(Half<Float>());
            Assert::IsTrue(clear > 0.0, L"the ball throws light on the screen", LINE_INFO());
            Assert::AreEqual(0.045, tinted / clear, 0.012, L"what the block leaves", LINE_INFO());
        }

        TEST_METHOD(aSceneWithoutGlassAndMirrorsHasNone)
        {
            auto scene = Scene();
            scene.getSceneObjects().push_back(whiteBox());
            scene.buildSceneGraph();
            auto light = std::make_unique<LightInfo>();
            light->position = Float4(Zero<Float>(), static_cast<Float>(3), Zero<Float>(), One<Float>());
            light->emittance = One<RGBS>();
            scene.getLights().push_back(std::move(light));
            Assert::IsTrue(trace(scene, 1024).map == nullptr);
        }

        TEST_METHOD(aCancelledPassLeavesNone)
        {
            auto scene = prismScene(spectral::Dispersion());
            auto configuration = RaytraceConfiguration();
            configuration.sceneShader = scene.get();
            configuration.maxTraceDepth = 8;
            configuration.maxDistance = static_cast<Float>(100);
            configuration.causticPhotons = 4096;
            const auto contexts = std::vector{scene->createSpectralContext(spectral::LAMBDA_MIN)};
            auto statistics = StatisticsCookie();
            Assert::IsTrue(
                traceCaustics(
                    configuration, contexts, OneW<Float4>(), Zero<Float>(), [] { return true; }, statistics
                ) == nullptr
            );
        }

        TEST_METHOD(aPassCancelledAtAnyTimeLeavesNone)
        {
            // stopped after more and more questions whether it is: while it sends the photons, and while it builds
            // their map, which takes longer than sending them where there are millions
            auto scene = prismScene(spectral::Dispersion());
            auto configuration = RaytraceConfiguration();
            configuration.sceneShader = scene.get();
            configuration.cullingOrientation = -1;
            configuration.maxTraceDepth = 8;
            configuration.maxDistance = static_cast<Float>(100);
            configuration.causticPhotons = 4096;
            const auto contexts = std::vector{scene->createSpectralContext(spectral::LAMBDA_MIN)};
            const auto askedUntil = [&](const int limit, bool& finished)
            {
                auto asked = std::atomic<int>();
                auto statistics = StatisticsCookie();
                const auto map = traceCaustics(
                    configuration, contexts, OneW<Float4>(), static_cast<Float>(1e-4),
                    [&asked, limit] { return ++asked > limit; }, statistics
                );
                finished = map != nullptr;
                return asked.load();
            };
            auto finished = false;
            const auto all = askedUntil(std::numeric_limits<int>::max(), finished);
            Assert::IsTrue(finished, L"not cancelled", LINE_INFO());
            // (16 chunks of 256 photons)
            Assert::IsTrue(all > 64, L"asked while the map is built too", LINE_INFO());
            for (auto limit = 0; limit < all; limit += 7)
            {
                (void)askedUntil(limit, finished);
                Assert::IsFalse(finished, L"cancelled", LINE_INFO());
            }
        }
    };
}
