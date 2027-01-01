#include "fog_test_scenes.h"

#include <raytracing/common/RefractionIndices.h>
#include <raytracing/common/StatisticsCookie.h>
#include <raytracing/geometry/forms/Box.h>
#include <raytracing/geometry/forms/Disc.h>
#include <raytracing/geometry/forms/Sphere.h>
#include <raytracing/scene/object_glows.h>
#include <raytracing/shading/Raytrace.h>
#include <raytracing/shading/fog/FogCache.h>
#include <raytracing/shading/fog/LightFluence.h>
#include <raytracing/shading/fog/UnsampledFogLights.h>
#include <raytracing/shading/fog/scatter_in_fog.h>
#include <raytracing/shading/spectral/lamp_spectrum.h>
#include <raytracing/shading/spectral/wavelengths.h>

#include <shading.h>

#include <algorithm>
#include <cmath>
#include <limits>
#include <memory>
#include <numbers>
#include <numeric>
#include <string>
#include <vector>

namespace raytracer::test
{
    using namespace shading;

    TEST_CLASS(ScatterInFogTest)
    {
        struct Setting
        {
            Scene scene{};
            std::unique_ptr<SpectralContext> context;
            // the same for the fog without samples
            std::unique_ptr<SpectralContext> unsampledContext;

            // with the lights and the fogs, and an opaque disc of the radius around the point across the direction
            Setting(
                const std::vector<LightInfo>& lights, const std::vector<FogVolume>& fogs,
                const Float4& discAt = pointOf(50, 0, 0), const Float discRadius = One<Float>()
            )
            {
                auto disc = std::make_unique<SceneObject>("disc");
                disc->setForm(std::make_unique<Disc>());
                disc->scale(Float3(discRadius, One<Float>(), discRadius));
                disc->translate(convert<Float3>(discAt));
                const auto none = Zero<Float4>();
                disc->setDiffusionShader(std::make_unique<Resources::ConstMaterialShader>(none));
                disc->setReflectanceShader(std::make_unique<Resources::ConstMaterialShader>(none));
                disc->setSpecularShader(std::make_unique<Resources::ConstMaterialShader>(none));
                disc->setRoughnessShader(std::make_unique<Resources::ConstMaterialShader>(none));
                disc->setEmittanceShader(std::make_unique<Resources::ConstMaterialShader>(none));
                disc->setTransmittanceShader(std::make_unique<Resources::ConstMaterialShader>(none));
                disc->setRefractionEtaShader(std::make_unique<Resources::ConstMaterialShader>(
                    RefractionIndices::refractionEta(RefractionIndices::Vacuum, RefractionIndices::Glass)
                ));
                scene.getSceneObjects().push_back(std::move(disc));
                scene.buildSceneGraph();
                for (const auto& light : lights)
                {
                    scene.getLights().push_back(std::make_unique<LightInfo>(light));
                }
                scene.setFog(fogs);
                update();
            }

            // After changes to the scene
            void update()
            {
                constexpr auto Hero = spectral::LAMBDA_MIN + static_cast<Float>(0.5) * spectral::LAMBDA_RANGE;
                context = std::make_unique<SpectralContext>(scene.createSpectralContext(Hero));
                const UnsampledFogLights unsampled(scene.getLights(), scene.getGlows());
                unsampledContext = std::make_unique<SpectralContext>(
                    scene.createSpectralContext(Hero, spectral::DELTA_LAMBDA, nullptr, &unsampled)
                );
            }

            // The light that the fog scatters towards the ray's origin, per white light's, as each of many pixels has
            // it
            // diffuse: as one of a surface's diffuse rays; cutoff: the least light that shows
            [[nodiscard]] std::vector<double> pixels(
                const Ray& ray, const double distance, const ASizeT samples, const int count,
                const bool diffuse = false, const double cutoff = 1e-6
            ) const
            {
                const auto white = context->fromRGB(zeroW(One<Float4>()));
                const auto perWhite = 1.0 / static_cast<double>(horizontalSum(white.data));
                std::vector<double> lights;
                FogCache cache(scene.getLights().size() + 1 + scene.getGlows().size());
                StatisticsCookie statistics{};
                const auto& itsContext = samples > Zero<ASizeT>() ? context : unsampledContext;
                for (auto pixel = 0; pixel < count; ++pixel)
                {
                    auto raytrace = Raytrace(
                        RayCast(ray, Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(1000)), nullptr, 0,
                        One<Float>(), itsContext.get(), deriveSeed(UInt_32{17}, static_cast<UInt_32>(pixel))
                    );
                    raytrace.diffuseBounce = diffuse;
                    const auto result = scatterInFog(
                        scene, raytrace, static_cast<Float>(distance), samples, static_cast<Float>(cutoff), cache,
                        statistics
                    );
                    Assert::AreEqual(
                        scene.getFog()->transmittance(ray, static_cast<Float>(distance)), result.transmittance,
                        static_cast<Float>(1e-6), L"the ray's transmittance", LINE_INFO()
                    );
                    lights.push_back(static_cast<double>(horizontalSum(result.light.data)) * perWhite);
                }
                Assert::IsTrue(
                    samples > Zero<ASizeT>() || statistics.shadowRays == Zero<ASizeT>(), L"no shadow rays", LINE_INFO()
                );
                return lights;
            }

            // Their mean
            [[nodiscard]] double
            scattered(
                const Ray& ray, const double distance, const ASizeT samples, const int count, const bool diffuse = false
            ) const
            {
                const auto lights = pixels(ray, distance, samples, count, diffuse);
                return std::accumulate(lights.begin(), lights.end(), 0.0) / count;
            }
        };

        static LightInfo white(const Float4& position)
        {
            LightInfo light;
            light.position = position;
            light.emittance = One<RGBS>();
            return light;
        }

        static double henyey(const double cosine, const double g)
        {
            return (1.0 - g * g) / (4.0 * std::numbers::pi * std::pow(1.0 + g * g - 2.0 * g * cosine, 1.5));
        }

        // The scattered light of a point light of intensity 1 by its definition in many steps; dark: whether a
        // point lies in shadow
        template <typename Shadow>
        static double reference(
            const std::vector<FogVolume>& fogs, const Ray& ray, const double distance, const Float4& light,
            const double albedo, const Shadow& dark
        )
        {
            const Fog fog(fogs);
            constexpr auto Steps = 4000;
            auto sum = 0.0;
            for (auto step = 0; step < Steps; ++step)
            {
                const auto t = static_cast<Float>((step + 0.5) * distance / Steps);
                const auto point = ray.origin + ray.direction * Float4(t);
                if (dark(point))
                {
                    continue;
                }
                const auto toLight = zeroW(light - point);
                const auto length = length3(toLight);
                const auto direction = toLight / Float4(length);
                const auto cosine = static_cast<double>(dot3(direction, ray.direction));
                const auto passed = static_cast<double>(
                    fog.transmittance(ray, t) * fog.transmittance(Ray(point, direction), length)
                );
                for (const auto& volume : fogs)
                {
                    sum += densityAt(volume, point) * henyey(cosine, static_cast<double>(volume.anisotropy)) * passed
                        / static_cast<double>(length * length);
                }
            }
            return sum * albedo * distance / Steps;
        }

    public:
        TEST_METHOD(aPointLightsScatteredLightIsTheIntegralAlongTheRay)
        {
            auto forward = mist(4);
            forward.anisotropy = static_cast<Float>(0.7);
            const auto light = pointOf(0.5, 1, 0.4);
            for (const auto& fogs : {std::vector{mist(4)}, std::vector{forward}, std::vector{groundMist(2, 0.7, 0)},
                                     std::vector{cloud(FogShape::Box, 2, 0), mist(10)}})
            {
                const Setting setting({white(light)}, fogs);
                for (const auto& ray : someRays(6, 2))
                {
                    const auto expected = reference(fogs, ray, 5, light, 1, [](const Float4&) { return false; });
                    Assert::AreEqual(
                        expected, setting.scattered(ray, 5, 4, 256), 0.02 * expected, L"with samples", LINE_INFO()
                    );
                    Assert::AreEqual(
                        expected, setting.scattered(ray, 5, 0, 1), 0.25 * expected, L"without", LINE_INFO()
                    );
                }
            }
        }

        TEST_METHOD(objectsCastShadowsIntoTheFog)
        {
            // a disc of radius 1 level at y = 0 below a point light at y = 2: below it a cone of shadow
            const auto light = pointOf(0, 2, 0);
            const std::vector fogs{mist(5)};
            const Setting setting({white(light)}, fogs, pointOf(0, 0, 0), One<Float>());
            const auto ray = Ray(pointOf(-6, -1.5, 0.3), directionOf(1, 0, 0));
            const auto dark = [](const Float4& point)
            {
                const auto scale = 2.0 / (2.0 - static_cast<double>(y(point)));
                const auto px = static_cast<double>(x(point)) * scale;
                const auto pz = static_cast<double>(z(point)) * scale;
                return y(point) < Zero<Float>() && px * px + pz * pz < 1.0;
            };
            const auto expected = reference(fogs, ray, 12, light, 1, dark);
            const auto open = reference(fogs, ray, 12, light, 1, [](const Float4&) { return false; });
            Assert::IsTrue(expected < 0.8 * open, L"the shadow shows", LINE_INFO());
            Assert::AreEqual(expected, setting.scattered(ray, 12, 4, 1024), 0.02 * expected, L"shadowed", LINE_INFO());
        }

        TEST_METHOD(manyLightsTogetherScatterTheSumOfEach)
        {
            // a sphere, a box, a spot and a directional light: together what they scatter one by one
            auto sphere = white(pointOf(1, 1, 0));
            sphere.radius = static_cast<Float>(0.3);
            auto box = white(pointOf(-1, 1.5, 0.5));
            box.halfExtents = Float4(
                static_cast<Float>(0.4), static_cast<Float>(0.1), static_cast<Float>(0.4), Zero<Float>()
            );
            box.emittingFaces = LightInfo::faceBit(1, false);
            auto spot = white(pointOf(0, 2, 0));
            spot.emittance = static_cast<Float>(8) * One<RGBS>();
            SpotLightGeometry geometry{};
            geometry.emitterHalfSize = Float4(
                static_cast<Float>(0.1), static_cast<Float>(0.1), Zero<Float>(), Zero<Float>()
            );
            geometry.shutterHalfSize = Float4(
                static_cast<Float>(0.2), static_cast<Float>(0.2), Zero<Float>(), Zero<Float>()
            );
            geometry.length = Half<Float>();
            spot.spot = geometry;
            auto sun = white(pointOf(0, 0, 0));
            sun.direction = directionOf(0.3, 1, 0.2);
            sun.emittance = static_cast<Float>(0.5) * One<RGBS>();
            const std::vector lights{sphere, box, spot, sun};
            // (a bounded fog: an endless one would hide the sun)
            auto hall = cloud(FogShape::Box, 6, 0);
            hall.halfExtents = zeroW(pointOf(4, 3, 4));
            const std::vector fogs{hall};
            const auto ray = Ray(pointOf(-3, 0.4, -0.2), directionOf(1, 0.05, 0.1));
            auto expected = 0.0;
            for (const auto& light : lights)
            {
                const Setting alone({light}, fogs);
                const auto one = alone.scattered(ray, 6, 8, 1024);
                Assert::IsTrue(one > 0.0, L"scatters", LINE_INFO());
                // (a narrow beam lies between few of the 8 fixed points)
                Assert::AreEqual(one, alone.scattered(ray, 6, 0, 1), 0.35 * one, L"without samples", LINE_INFO());
                expected += one;
            }
            const Setting together(lights, fogs);
            Assert::AreEqual(expected, together.scattered(ray, 6, 4, 2048), 0.02 * expected, L"the sum", LINE_INFO());
        }

        TEST_METHOD(blackFogScattersNothing)
        {
            auto smoke = mist(3);
            smoke.albedo = Zero<Float4>();
            const Setting setting({white(pointOf(0, 1, 0))}, {smoke});
            const auto ray = Ray(pointOf(-2, 0, 0), directionOf(1, 0, 0));
            Assert::AreEqual(0.0, setting.scattered(ray, 4, 8, 4), L"no light", LINE_INFO());
        }

        TEST_METHOD(ambientLightFillsTheFog)
        {
            // fog of albedo 1/2 in even light of radiance 1: as dense as the ray sees it, half of that light
            auto grey = mist(3);
            grey.albedo = zeroW(Half<Float4>());
            Setting setting({}, {grey});
            setting.scene.setAmbientLight(One<RGBS>());
            setting.context = std::make_unique<SpectralContext>(
                setting.scene.createSpectralContext(spectral::LAMBDA_MIN + Half<Float>() * spectral::LAMBDA_RANGE)
            );
            const auto ray = Ray(pointOf(-2, 0, 0), directionOf(1, 0, 0));
            Assert::AreEqual(
                0.5 * (1.0 - std::exp(-2.0)), setting.scattered(ray, 6, 8, 1), 1e-3, L"half of what it takes",
                LINE_INFO()
            );
        }

        TEST_METHOD(anEvenEnvironmentScattersAsItIsSeen)
        {
            // an environment of radiance 1 from everywhere, alike for every phase function: the light that comes in
            // from all directions through the fog of the box, scattered once
            for (const auto g : {0.0, 0.6})
            {
                auto thin = cloud(FogShape::Ellipsoid, 100, 0);
                thin.halfExtents = zeroW(One<Float4>());
                thin.anisotropy = static_cast<Float>(g);
                Setting setting({}, {thin});
                auto image = HDRImage(Size2(8, 4));
                for (auto index = Zero<ASizeT>(); index < 32; ++index)
                {
                    store(One<Float4>(), image.getData() + index);
                }
                setting.scene.setBackgroundShader(std::make_unique<EnvironmentShader>(
                    image, EnvironmentProjection::LatitudeLongitude
                ));
                setting.context = std::make_unique<SpectralContext>(
                    setting.scene.createSpectralContext(spectral::LAMBDA_MIN + Half<Float>() * spectral::LAMBDA_RANGE)
                );
                const auto origin = pointOf(-3, 1, -0.4);
                const auto ray = Ray(origin, normalize3(thin.center - origin));
                // nearly transparent: its depth along the ray, but for the 1 % the light loses on its way in and out
                const auto depth = 1.0 - static_cast<double>(setting.scene.getFog()->transmittance(ray, 10));
                Assert::AreEqual(
                    depth, setting.scattered(ray, 10, 8, 2048), 0.03 * depth, std::to_wstring(g).c_str(), LINE_INFO()
                );
            }
        }

        // Portals change where the samples look, not the light: an uneven environment's and a sun's, with a portal that
        // much of their light comes through and much doesn't
        TEST_METHOD(portalsLeaveTheLightAsItIs)
        {
            auto image = HDRImage(Size2(16, 8));
            for (auto index = Zero<ASizeT>(); index < 128; ++index)
            {
                // brighter towards the top and to one side
                const auto bright = static_cast<Float>(index < 64 ? 2 : 0.3) + static_cast<Float>(index % 16 / 8);
                store(Float4(bright), image.getData() + index);
            }
            auto sun = white(pointOf(0, 0, 0));
            sun.direction = directionOf(0.3, 1, 0.2);
            sun.setAngularRadius(static_cast<Float>(0.01));
            const auto window = EnvironmentPortal(
                pointOf(0, 2, 0), OneX<Float4>(), OneZ<Float4>(), static_cast<Float>(0.8), static_cast<Float>(0.6)
            );
            const auto ray = Ray(pointOf(-3, 1, -0.3), directionOf(1, -0.1, 0.1));
            for (const auto isSun : {false, true})
            {
                const auto lightWith = [&](const bool portal)
                {
                    // (the disc hides a part of the sky; an endless fog would hide all of it)
                    Setting setting(
                        isSun ? std::vector{sun} : std::vector<LightInfo>{}, {cloud(FogShape::Box, 4, 0)},
                        pointOf(0.8, 2.2, 0), static_cast<Float>(0.7)
                    );
                    if (!isSun)
                    {
                        setting.scene.setBackgroundShader(std::make_unique<EnvironmentShader>(
                            image, EnvironmentProjection::LatitudeLongitude
                        ));
                    }
                    if (portal)
                    {
                        setting.scene.setEnvironmentPortals(std::span(&window, 1));
                    }
                    setting.update();
                    return setting.scattered(ray, 6, 8, 4096);
                };
                const auto expected = lightWith(false);
                Assert::IsTrue(expected > 1e-3, L"there is light", LINE_INFO());
                Assert::AreEqual(
                    1.0, lightWith(true) / expected, 0.03, isSun ? L"the sun's" : L"the environment's", LINE_INFO()
                );
            }
        }

        // A glowing object that is no light has the halo of a sphere light as bright
        TEST_METHOD(aGlowingObjectHasAHalo)
        {
            constexpr auto Radius = 0.2;
            constexpr auto Radiance = 5.0;
            SceneObject ball("ball");
            ball.setForm(std::make_unique<Sphere>());
            ball.scale(Float3(static_cast<Float>(Radius)));
            ball.translate(Float3(Zero<Float>(), One<Float>(), Zero<Float>()));
            ball.setEmittanceShader(
                std::make_unique<Resources::ConstMaterialShader>(zeroW(Float4(static_cast<Float>(Radiance))))
            );
            auto light = white(pointOf(0, 1, 0));
            light.radius = static_cast<Float>(Radius);
            light.emittance = static_cast<Float>(Radiance * std::numbers::pi * Radius * Radius) * One<RGBS>();
            const Setting sphere({light}, {mist(6)});
            Setting glowing({}, {mist(6)});
            glowing.scene.setGlows(objectGlows(ball, {}));
            glowing.update();
            Assert::AreEqual(One<ASizeT>(), glowing.context->fog.glows.size(), L"one glow", LINE_INFO());
            for (const auto beside : {0.3, 1.0})
            {
                const auto ray = Ray(pointOf(-2, 1 + beside, 0), directionOf(1, 0, 0));
                const auto expected = sphere.scattered(ray, 5, 32, 256);
                Assert::AreEqual(1.0, glowing.scattered(ray, 5, 8, 1024) / expected, 0.03, L"the halo", LINE_INFO());
            }
            // a halo that no pixel shows takes no samples
            ball.setEmittanceShader(
                std::make_unique<Resources::ConstMaterialShader>(zeroW(Float4(static_cast<Float>(1e-7))))
            );
            glowing.scene.setGlows(objectGlows(ball, {}));
            glowing.update();
            const auto ray = Ray(pointOf(-2, 2, 0), directionOf(1, 0, 0));
            Assert::AreEqual(0.0, glowing.scattered(ray, 5, 8, 16), L"too dim", LINE_INFO());
        }

        // The diffuse rays, one sample each of a few of the lights, find the same light on the mean
        TEST_METHOD(diffuseRaysFindTheSameLight)
        {
            std::vector<LightInfo> lights;
            for (auto index = 0; index < 10; ++index)
            {
                auto light = white(pointOf(-2 + 0.45 * index, 1.5 + 0.1 * (index % 3), 0.5 - 0.2 * (index % 4)));
                light.emittance = static_cast<Float>(0.3 + index % 4) * One<RGBS>();
                lights.push_back(light);
            }
            auto sun = white(pointOf(0, 0, 0));
            sun.direction = directionOf(0.3, 1, 0.2);
            lights.push_back(sun);
            const Setting setting(lights, {mist(5), cloud(FogShape::Box, 1, 0.3)});
            const auto ray = Ray(pointOf(-3, 1.1, -0.3), directionOf(1, 0, 0));
            const auto expected = setting.scattered(ray, 6, 64, 256);
            Assert::AreEqual(1.0, setting.scattered(ray, 6, 8, 40000, true) / expected, 0.03, L"the mean", LINE_INFO());
            // without samples about the same: each light it takes by its row, a camera's ray by the estimates
            Assert::AreEqual(1.0, setting.scattered(ray, 6, 0, 20000, true) / expected, 0.15, L"rows", LINE_INFO());
            Assert::AreEqual(1.0, setting.scattered(ray, 6, 0, 1) / expected, 0.15, L"estimates", LINE_INFO());
        }

        // A city's lamps: each of them too faint to show in a ray's fog, all of them together not. A ray picks among
        // them, the more rarely the fainter they are, and keeps their light on the mean
        TEST_METHOD(manyFaintLightsKeepTheirLight)
        {
            std::vector<LightInfo> lights;
            for (auto index = 0; index < 144; ++index)
            {
                auto light = white(pointOf((index % 12 - 5.5) * 2.0, -1.5, (index / 12 - 5.5) * 2.0));
                // some a hundred times as bright as others
                light.emittance = One<RGBS>() * static_cast<Float>(0.004 * std::pow(10.0, index % 3));
                lights.push_back(light);
            }
            const Setting setting(lights, {groundMist(6, 2, -1)}, pointOf(0, -1, 0), Two<Float>());
            for (const auto& ray : {Ray(pointOf(-14, 0.5, 0.3), directionOf(1, 0, 0.1)),
                                    Ray(pointOf(-6, 3, -5), directionOf(1, -0.4, 1))})
            {
                const auto all = setting.scattered(ray, 20, 8, 4096);
                const auto picked = setting.pixels(ray, 20, 8, 4096, false, 0.02);
                const auto mean = std::accumulate(picked.begin(), picked.end(), 0.0) / 4096;
                Assert::AreEqual(all, mean, 0.02 * all, L"a camera's ray", LINE_INFO());
                Assert::AreEqual(
                    all, setting.scattered(ray, 20, 8, 65536, true), 0.03 * all, L"diffuse rays", LINE_INFO()
                );
            }
        }

        // Without samples, the setting below one sample, a ray keeps the light of lamps that show and of those that
        // don't, with rows for no more lights than a ray with a sample takes
        TEST_METHOD(withoutSamplesTheLightStaysWithoutMoreWork)
        {
            for (const auto count : {24, 144})
            {
                for (const auto beams : {false, true})
                {
                    std::vector<LightInfo> lights;
                    for (auto index = 0; index < count; ++index)
                    {
                        auto light = white(pointOf((index % 12 - 5.5) * 2.0, -1.5, (index / 12 - 5.5) * 2.0));
                        light.emittance = RGBS(One<Float>(), Half<Float>(), static_cast<Float>(0.2))
                            * static_cast<Float>(0.004 * std::pow(10.0, index % 3));
                        if (beams && index % 4 == 0)
                        {
                            // a panel that shines up
                            light.halfExtents = Float4(
                                static_cast<Float>(0.3), Zero<Float>(), static_cast<Float>(0.2), Zero<Float>()
                            );
                            light.emittingFaces = LightInfo::faceBit(1, true);
                        }
                        lights.push_back(light);
                    }
                    // one that thins out, an even one and one with a gap
                    auto hall = cloud(FogShape::Box, 6, 0);
                    hall.halfExtents = zeroW(pointOf(4, 3, 8));
                    for (const auto& fogs :
                         {std::vector{groundMist(6, 2, -1)}, std::vector{mist(8)}, std::vector{hall, mist(30)}})
                    {
                        const Setting setting(lights, fogs, pointOf(50, 0, 0));
                        for (const auto& ray : {Ray(pointOf(-14, 0.5, 0.3), directionOf(1, 0, 0.1)),
                                                Ray(pointOf(-6, 3, -5), directionOf(1, -0.4, 1)),
                                                Ray(pointOf(-14, 0, -4), directionOf(1, 0.1, 0.1))})
                        {
                            const auto expected = setting.scattered(ray, 20, 32, 64);
                            Assert::IsTrue(expected > 0.0, L"scatters", LINE_INFO());
                            for (const auto cutoff : {1e-6, 0.02})
                            {
                                const auto found = setting.pixels(ray, 20, 0, 1, false, cutoff).front();
                                Assert::AreEqual(1.0, found / expected, 0.12, L"the same light", LINE_INFO());
                            }
                        }
                    }
                }
            }
        }

        // What a pixel's fog is expected to have doesn't depend on which lights its ray picks (the denoiser goes by it)
        TEST_METHOD(whatIsExpectedOfManyLightsHasNoNoise)
        {
            std::vector<LightInfo> lights;
            for (auto index = 0; index < 100; ++index)
            {
                auto light = white(pointOf((index % 10 - 4.5) * 2.0, 1, (index / 10 - 4.5) * 2.0));
                light.emittance = One<RGBS>() * static_cast<Float>(0.02);
                lights.push_back(light);
            }
            const Setting setting(lights, {mist(8)});
            const auto ray = Ray(pointOf(-12, 0, 0.3), directionOf(1, 0, 0.1));
            FogCache cache(setting.scene.getLights().size() + 1);
            StatisticsCookie statistics{};
            const auto expectedOf = [&](const int pixel, const double cutoff)
            {
                const auto raytrace = Raytrace(
                    RayCast(ray, Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(1000)), nullptr, 0,
                    One<Float>(), setting.context.get(), deriveSeed(UInt_32{17}, static_cast<UInt_32>(pixel))
                );
                return scatterInFog(
                    setting.scene, raytrace, static_cast<Float>(20), 8, static_cast<Float>(cutoff), cache, statistics
                ).expected;
            };
            const auto exact = expectedOf(0, 1e-6);
            Assert::AreEqual(ASizeT{100}, cache.rows.size(), L"a row for every light that shows", LINE_INFO());
            const auto expected = expectedOf(0, 0.02);
            Assert::IsTrue(cache.rows.size() < 50, L"fewer rows for faint lights", LINE_INFO());
            for (auto pixel = 1; pixel < 64; ++pixel)
            {
                Assert::AreEqual(expected, expectedOf(pixel, 0.02), L"every pixel", LINE_INFO());
            }
            Assert::IsTrue(expected > Half<Float>() * exact && expected < Two<Float>() * exact, L"about", LINE_INFO());
        }

        TEST_METHOD(aSmallDenseFogInAHazeIsNoSpeckle)
        {
            // a ball of half a unit in a thin haze 40 deep: each pixel's 8 samples find about the light of many
            const auto light = white(pointOf(0.5, 2.5, 0.4));
            auto ball = cloud(FogShape::Ellipsoid, 0.5, 0);
            ball.center = pointOf(0, 1, 0);
            ball.halfExtents = zeroW(Float4(static_cast<Float>(0.25)));
            const Setting setting({light}, {mist(100), ball});
            const auto ray = Ray(pointOf(-10, 1, 0), directionOf(1, 0, 0));
            const auto expected = setting.scattered(ray, 40, 64, 400);
            auto squares = 0.0;
            constexpr auto Pixels = 200;
            for (const auto pixel : setting.pixels(ray, 40, 8, Pixels))
            {
                squares += (pixel / expected - 1.0) * (pixel / expected - 1.0);
            }
            const auto spread = std::sqrt(squares / Pixels);
            Assert::IsTrue(spread < 0.1, std::to_wstring(spread).c_str(), LINE_INFO());
        }

        TEST_METHOD(whereFogsMeetIsNoSpeckle)
        {
            // where two fogs overlap, or a form's parts have a gap between them, each pixel's 8 samples find about the
            // light of many, as in one fog (thin ones: through dense ones, how much of the light arrives differs along
            // the ray, which the picks don't know)
            const auto light = white(pointOf(0.5, 3.5, 0.4));
            auto ellipsoid = cloud(FogShape::Ellipsoid, 3, 0);
            ellipsoid.center = pointOf(-0.3, 0.8, 0);
            const auto worst = [&light](const std::vector<FogVolume>& fogs)
            {
                const Setting setting({light}, fogs);
                auto most = 0.0;
                auto allNumbers = true;
                auto lit = 0;
                for (const auto& ray : someRays(200, 2.5))
                {
                    const auto expected = setting.scattered(ray, 8, 64, 16);
                    if (!(expected > 1e-4))
                    {
                        continue;
                    }
                    ++lit;
                    for (const auto pixel : setting.pixels(ray, 8, 8, 64))
                    {
                        // a NaN never raises the maximum
                        allNumbers = allNumbers && pixel == pixel;
                        most = std::max(most, pixel / expected);
                    }
                }
                Assert::IsTrue(lit > 20, std::to_wstring(lit).c_str(), LINE_INFO());
                Assert::IsTrue(allNumbers, L"a pixel that is no number", LINE_INFO());
                return most;
            };
            const auto one = worst({ellipsoid});
            for (const auto& fogs :
                 {std::vector{ellipsoid, cloud(FogShape::Box, 2, 0)}, std::vector{formCloud(hollowBox(), 2)},
                  std::vector{mist(30), ellipsoid, formCloud(hollowBox(), 2)}})
            {
                const auto several = worst(fogs);
                Assert::IsTrue(
                    several < 1.5, (std::to_wstring(several) + L", in one " + std::to_wstring(one)).c_str(), LINE_INFO()
                );
            }
        }

        TEST_METHOD(theExpectedLightIsAboutTheLightAtAnyWavelengths)
        {
            // a white light and one of sodium's lines, which most narrow tents miss: the same expected light in every
            // context, about the mean over them; the ambient light's part too
            auto sodium = LightInfo::banded(spectral::lampSpectrum(spectral::Lamp::Sodium), One<Float>());
            sodium.position = pointOf(-0.5, 2, 1);
            Setting setting({white(pointOf(0.5, 2.5, 0.4)), sodium}, {mist(5), cloud(FogShape::Box, 0.5, 0.3)});
            setting.scene.setAmbientLight(static_cast<Float>(0.1) * One<RGBS>());
            const auto ray = Ray(pointOf(-3, 1.1, -0.3), directionOf(1, 0, 0));
            FogCache cache(setting.scene.getLights().size() + 1);
            StatisticsCookie statistics{};
            constexpr auto Contexts = 16;
            constexpr auto Step = static_cast<Float>(1.0 / Contexts) * spectral::DELTA_LAMBDA;
            auto light = 0.0;
            auto first = Zero<Float>();
            auto dark = 0;
            for (auto index = 0; index < Contexts; ++index)
            {
                const auto context = setting.scene.createSpectralContext(
                    spectral::LAMBDA_MIN + (static_cast<Float>(index) + Half<Float>()) * Step, Two<Float>() * Step
                );
                // (all but one of its lines are weak)
                const auto& lamp = context.fog.lights[context.fog.lights.size() - One<ASizeT>()];
                dark += lamp.power < static_cast<Float>(0.1) * lamp.brightness;
                const auto raytrace = Raytrace(
                    RayCast(ray, Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(1000)), nullptr, 0,
                    One<Float>(), &context, UInt_32{5}
                );
                const auto result = scatterInFog(
                    setting.scene, raytrace, static_cast<Float>(8), 256, static_cast<Float>(1e-6), cache, statistics
                );
                first = index == 0 ? result.expected : first;
                Assert::AreEqual(first, result.expected, static_cast<Float>(1e-5) * first, L"the same", LINE_INFO());
                light += static_cast<double>(horizontalSum(result.light.data)) / Contexts;
            }
            Assert::IsTrue(dark > 0, L"contexts without a line", LINE_INFO());
            Assert::AreEqual(light, static_cast<double>(first), 0.25 * light, L"about the light", LINE_INFO());
        }

        TEST_METHOD(aRayIntoTheSkyLeavesTheGroundMistLit)
        {
            // a ray that hits nothing has no end, the mist thins out above the ground: the light of a sun and of a lamp
            // that it scatters is that of the ray's first 40 units, which hold all of it
            auto sun = white(pointOf(0, 0, 0));
            sun.direction = directionOf(0.3, 1, 0.2);
            for (const auto& light : {sun, white(pointOf(0.5, 2, 1))})
            {
                for (const auto& volumes :
                     {std::vector{groundMist(3, 0.7, 0)},
                      std::vector{groundMist(3, 0.7, 0), cloud(FogShape::Box, 2, 0)}})
                {
                    const Setting setting({light}, volumes);
                    for (const auto& direction : {directionOf(0.5, 0.4, 0.1), directionOf(0, 1, 0)})
                    {
                        const auto ray = Ray(pointOf(-1, 0.2, -0.3), direction);
                        const auto expected = setting.scattered(ray, 40, 32, 200);
                        const auto endless = static_cast<double>(std::numeric_limits<Float>::max());
                        Assert::IsTrue(expected > 1e-3, L"there is light", LINE_INFO());
                        Assert::AreEqual(
                            1.0, setting.scattered(ray, endless, 8, 400) / expected, 0.02, L"with samples", LINE_INFO()
                        );
                        Assert::AreEqual(
                            1.0, setting.scattered(ray, endless, 0, 1) / expected, 0.2, L"without", LINE_INFO()
                        );
                    }
                }
            }
        }

        TEST_METHOD(aFormsFogScattersAsItsPartsDo)
        {
            // the box without the ball and the ball scatter together what the box does
            const auto light = white(pointOf(0.5, 2.5, 0.4));
            const auto ray = Ray(pointOf(-3, 1.1, -0.3), directionOf(1, 0, 0));
            const Setting whole({light}, {cloud(FogShape::Box, 2, 0)});
            const Setting parts({light}, {formCloud(hollowBox(), 2), hollow(2)});
            const Setting formAlone({light}, {formCloud(hollowBox(), 2)});
            const auto expected = whole.scattered(ray, 8, 8, 400);
            Assert::AreEqual(1.0, parts.scattered(ray, 8, 8, 400) / expected, 0.01, L"the same", LINE_INFO());
            const auto alone = formAlone.scattered(ray, 8, 8, 400) / expected;
            Assert::IsTrue(alone > 0.1 && alone < 0.7, std::to_wstring(alone).c_str(), LINE_INFO());
        }

        TEST_METHOD(aShadowRayTakesNoFogInsideGlass)
        {
            // clear glass without a refraction, 1 thick between the point and the light, 4 apart
            Setting setting({white(pointOf(0, 0, 4))}, {mist(2)});
            auto glass = std::make_unique<SceneObject>("glass");
            glass->setForm(std::make_unique<Box>());
            glass->scale(Float3(One<Float>(), One<Float>(), Half<Float>()));
            glass->translate(Float3(Zero<Float>(), Zero<Float>(), Two<Float>()));
            const auto none = Zero<Float4>();
            glass->setDiffusionShader(std::make_unique<Resources::ConstMaterialShader>(none));
            glass->setReflectanceShader(std::make_unique<Resources::ConstMaterialShader>(none));
            glass->setSpecularShader(std::make_unique<Resources::ConstMaterialShader>(none));
            glass->setRoughnessShader(std::make_unique<Resources::ConstMaterialShader>(none));
            glass->setEmittanceShader(std::make_unique<Resources::ConstMaterialShader>(none));
            glass->setTransmittanceShader(
                std::make_unique<Resources::ConstMaterialShader>(zeroW(Float4(static_cast<Float>(1e6))))
            );
            glass->setRefractionEtaShader(std::make_unique<Resources::ConstMaterialShader>(One<Float4>()));
            setting.scene.getSceneObjects().push_back(std::move(glass));
            setting.scene.buildSceneGraph();
            FogCache cache(2);
            StatisticsCookie statistics{};
            const auto passed = [&](const Float4& point)
            {
                const auto direction = directionOf(0, 0, 1);
                constexpr auto Distance = static_cast<Float>(4);
                const auto lit = setting.scene.litFractionInAir(
                    point, direction, Distance, Zero<Float4::VectorBoolType>(), 0, *setting.context, cache.shadowCache,
                    statistics
                );
                return static_cast<double>(
                    spectral::spectralMax(lit) * setting.scene.getFog()->transmittance(Ray(point, direction), Distance)
                );
            };
            Assert::AreEqual(std::exp(-1.5), passed(pointOf(0, 0, 0)), 1e-3, L"3 of 4 in fog", LINE_INFO());
            Assert::AreEqual(std::exp(-2.0), passed(pointOf(3, 0, 0)), 1e-3, L"beside the glass", LINE_INFO());
        }
    };
}
