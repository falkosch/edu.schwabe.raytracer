#include "fog_test_scenes.h"

#include <raytracing/common/HDRImage.h>
#include <raytracing/common/float_array.h>
#include <raytracing/common/spread_direction.h>
#include <raytracing/common/StatisticsCookie.h>
#include <raytracing/geometry/forms/Box.h>
#include <raytracing/geometry/forms/RoundCone.h>
#include <raytracing/geometry/forms/Sphere.h>
#include <raytracing/geometry/forms/Torus.h>
#include <raytracing/geometry/forms/TruncatedPyramid.h>
#include <raytracing/shading/PhotometricProfile.h>
#include <raytracing/shading/SpotGobo.h>
#include <raytracing/shading/Raytrace.h>
#include <raytracing/shading/brdf/SpecularFresnel.h>
#include <raytracing/shading/fog/FogLight.h>
#include <raytracing/shading/fog/LightFluence.h>
#include <raytracing/shading/fog/UnsampledFogLight.h>
#include <raytracing/shading/spectral/wavelengths.h>

#include <shading.h>

#include <cmath>
#include <functional>
#include <memory>
#include <numbers>
#include <string>
#include <vector>

namespace raytracer::test
{
    using namespace shading;

    TEST_CLASS(LightFluenceTest)
    {
        using Lights = std::vector<std::pair<std::wstring, LightInfo>>;

        // The light's fluence per emittance at the point as many samples give it, each weighed by the cosine to a
        // normal where there is one: the irradiance of a surface with that normal, all of the light's directions
        static double mean(
            const LightInfo& light, const bool traced, const Float4& point, const int blocks,
            const Float4* const normal = nullptr
        )
        {
            auto sum = 0.0;
            for (auto block = 0; block < blocks; ++block)
            {
                Float8 xiX, xiY;
                sequencePoints2D(sequenceOffset2D(One<UInt_32>()), static_cast<ASizeT>(block) * Float8::SIZE, xiX, xiY);
                const auto pick = sequencePoint2D(Two<UInt_32>(), static_cast<ASizeT>(block));
                const auto xiPick = sequencePoints1D(UInt_32{3}, static_cast<ASizeT>(block) * Float8::SIZE);
                const auto fluence = LightFluence::sample(light, traced, point, xiX, xiY, xiPick, x(pick));
                if (!(fluence.factor > Zero<Float>()))
                {
                    continue;
                }
                Assert::AreEqual(
                    One<Float>(), length3(fluence.direction), static_cast<Float>(1e-4), L"a unit direction", LINE_INFO()
                );
                const auto colour = std::pow(0.8, static_cast<double>(fluence.bounces));
                const auto cosine = normal ? std::max(static_cast<double>(dot3(fluence.direction, *normal)), 0.0) : 1.0;
                sum += static_cast<double>(fluence.factor) * cosine * colour;
            }
            return sum / blocks;
        }

        static LightInfo white(const Float4& position)
        {
            LightInfo light;
            light.position = position;
            light.emittance = One<RGBS>();
            return light;
        }

        static LightInfo spot(const double emitterRadius, const bool rectangles)
        {
            auto light = white(pointOf(0.2, 1, 0.1));
            SpotLightGeometry geometry{};
            geometry.axis = directionOf(0.3, -1, 0.2);
            geometry.tangentU = normalize3(cross3(OneZ<Float4>(), geometry.axis));
            geometry.tangentV = cross3(geometry.axis, geometry.tangentU);
            const auto radius = static_cast<Float>(emitterRadius);
            geometry.emitterHalfSize = Float4(
                radius, radius * static_cast<Float>(rectangles ? 0.5 : 1), Zero<Float>(), Zero<Float>()
            );
            geometry.shutterHalfSize = Float4(
                static_cast<Float>(0.25), static_cast<Float>(0.25), Zero<Float>(), Zero<Float>()
            );
            geometry.length = Half<Float>();
            if (rectangles)
            {
                geometry.emitterShape = SpotShape::Rectangle;
                geometry.shutterShape = SpotShape::Rectangle;
            }
            light.spot = geometry;
            return light;
        }

        static LightInfo form(std::shared_ptr<const Form> shape, const Float3& scale)
        {
            auto light = white(pointOf(-0.2, 0.9, 0.3));
            const auto axes = transpose(slantedAxes());
            const auto columns = MFloat4x4(
                axes.row0 * Float4(xxxx(convert<Float4>(scale))), axes.row1 * Float4(yyyy(convert<Float4>(scale))),
                axes.row2 * Float4(zzzz(convert<Float4>(scale))), OneW<Float4>()
            );
            light.form = FormLightGeometry::of(std::move(shape), transpose(columns));
            Assert::IsTrue(light.form.has_value(), L"a form light", LINE_INFO());
            return light;
        }

        static LightInfo shape(const ShapeLightKind kind, const bool twoSided)
        {
            auto light = white(pointOf(0.1, 1.1, 0));
            ShapeLightGeometry geometry{};
            geometry.kind = kind;
            geometry.axis = directionOf(0.2, -1, 0.4);
            geometry.tangentU = normalize3(cross3(OneZ<Float4>(), geometry.axis));
            geometry.tangentV = cross3(geometry.axis, geometry.tangentU);
            geometry.radius = static_cast<Float>(0.3);
            geometry.halfLength = static_cast<Float>(0.6);
            geometry.twoSided = twoSided;
            light.shape = geometry;
            return light;
        }

        // A light of each kind
        static Lights allLights()
        {
            Lights lights;
            lights.emplace_back(L"point", white(pointOf(0, 1, 0)));
            auto sphere = white(pointOf(0, 1, 0));
            sphere.radius = static_cast<Float>(0.3);
            lights.emplace_back(L"sphere", sphere);
            auto box = white(pointOf(0, 1, 0.2));
            box.halfExtents = Float4(
                static_cast<Float>(0.5), static_cast<Float>(0.2), static_cast<Float>(0.3), Zero<Float>()
            );
            box.orientation = slantedAxes();
            box.emittingFaces = LightInfo::AllFaces;
            lights.emplace_back(L"box", box);
            box.emittingFaces = LightInfo::faceBit(1, false);
            lights.emplace_back(L"box of one face", box);
            box.halfExtents = Float4(static_cast<Float>(0.5), Zero<Float>(), static_cast<Float>(0.3), Zero<Float>());
            lights.emplace_back(L"panel", box);
            lights.emplace_back(L"point spot", spot(0, false));
            lights.emplace_back(L"disc spot", spot(0.15, false));
            lights.emplace_back(L"rectangle spot", spot(0.3, true));
            auto lens = spot(0.1, false);
            lens.spot->lensPower = static_cast<Float>(1.5);
            lights.emplace_back(L"spot with a lens", lens);
            auto focused = spot(0.1, true);
            focused.spot->lensPower = static_cast<Float>(2.3);
            lights.emplace_back(L"focused spot", focused);
            auto tilted = spot(0.1, false);
            tilted.spot->shutterTilt = Float4(
                static_cast<Float>(std::cos(0.4)), static_cast<Float>(std::sin(0.4)), One<Float>(), Zero<Float>()
            );
            lights.emplace_back(L"tilted spot", tilted);
            auto honeycomb = spot(0.2, false);
            honeycomb.spot->honeycombSlope = static_cast<Float>(2);
            lights.emplace_back(L"spot with a honeycomb", honeycomb);
            lights.emplace_back(L"disc", shape(ShapeLightKind::Disc, false));
            lights.emplace_back(L"disc of two sides", shape(ShapeLightKind::Disc, true));
            lights.emplace_back(L"tube", shape(ShapeLightKind::Tube, false));
            const auto even = Float3(static_cast<Float>(0.3), static_cast<Float>(0.4), static_cast<Float>(0.3));
            lights.emplace_back(
                L"round cone",
                form(std::make_shared<RoundCone>(static_cast<Float>(0.5), static_cast<Float>(0.2)), even)
            );
            lights.emplace_back(L"ring", form(std::make_shared<Torus>(static_cast<Float>(0.2)), even));
            lights.emplace_back(
                L"pyramid", form(std::make_shared<TruncatedPyramid>(
                    Float2(One<Float>(), One<Float>()), Float2(static_cast<Float>(0.3), static_cast<Float>(0.3))
                ), even)
            );
            return lights;
        }

        // A spot whose hull reflects 0.8 of the light, a cone or between rectangles
        static LightInfo mirroredSpot(const bool rectangles)
        {
            auto light = spot(0.1, rectangles);
            light.spot->buildHull(zeroW(Float4(static_cast<Float>(0.8))));
            return light;
        }

        // The light as the fog's samples are picked, of the emittance 1 at each wavelength
        static std::vector<FogLight> fogLightsOf(const LightInfo& light)
        {
            std::vector<FogLight> fogLights;
            spectral::Spectrum emittance{};
            emittance.data = One<spectral::SpectralVector>();
            FogLight::add(light, 0, emittance, emittance, fogLights);
            return fogLights;
        }

        // The fluence per emittance at the point that the picks go by: 0 outside the fog light's bounds
        static double estimatedFluence(const FogLight& fogLight, const Float4& point)
        {
            // (a short ray from the point on, away from the light's center)
            const auto away = point - fogLight.center;
            const auto ray = Ray(point, normalize3(away));
            auto from = Zero<Float>();
            auto to = static_cast<Float>(1e-3);
            if (!fogLight.clip(ray, from, to))
            {
                return 0.0;
            }
            // (the power is summed over the 8 wavelengths)
            return static_cast<double>(
                fogLight.power * x1(fogLight.sharesAt(ray, Zero<Float8>())) / (dot3(away, away) + fogLight.sizeSquared)
            ) / 8;
        }

        // The irradiance per emittance of a surface at the point, by the scene shader with many shadow rays
        static double irradiance(const LightInfo& light, const Float4& point, const Float4& normal)
        {
            Scene scene{};
            auto aside = std::make_unique<SceneObject>("aside");
            aside->setForm(std::make_unique<Sphere>());
            aside->translate(Float3(static_cast<Float>(50), Zero<Float>(), Zero<Float>()));
            scene.getSceneObjects().push_back(std::move(aside));
            scene.buildSceneGraph();
            scene.getLights().push_back(std::make_unique<LightInfo>(light));
            const auto context =
                scene.createSpectralContext(spectral::LAMBDA_MIN + Half<Float>() * spectral::LAMBDA_RANGE);
            SceneIntersection surface{};
            surface.vertex = point;
            surface.surfaceNormal = normal;
            surface.smoothedNormal = normal;
            const Raytrace incident{
                RayCast{
                    Ray{point + normal * Two<Float4>(), -normal}, Zero<Float4::VectorBoolType>(), Size2(0, 0),
                    static_cast<Float>(100)
                },
                nullptr, 0, One<Float>(), &context
            };
            PerLightShadowCache::ShadowCacheType shadowCache(1);
            StatisticsCookie statistics{};
            const auto lighting = scene.sampleLighting(
                incident, Float4(static_cast<Float>(1e-7)), Half<Float>(), brdf::SpecularFresnel(), surface, 4096, 0, 0,
                shadowCache, statistics, 0, 0
            );
            const auto lit = context.fromRGB(zeroW(One<Float4>()));
            return static_cast<double>(horizontalSum(lighting.diffuse.data) / horizontalSum(lit.data));
        }

        static std::vector<Float4> points()
        {
            return {
                pointOf(0.3, -0.5, 0.2), pointOf(0.9, -0.2, 0.6), pointOf(-1.4, 0.3, 0.8), pointOf(0.2, 2.4, -0.7),
                pointOf(1, 0.9, 0.1), pointOf(-0.3, 1.2, -1.5)
            };
        }

    public:
        TEST_METHOD(eachLightsFluenceLightsASurfaceAsTheSceneShaderDoes)
        {
            // the samples' directions, weighed by a surface's cosines, are that surface's irradiance, for surfaces
            // facing the light and grazed by it
            for (const auto& [name, light] : allLights())
            {
                auto lit = 0;
                const auto places = points();
                for (auto place = Zero<ASizeT>(); place < places.size(); ++place)
                {
                    const auto& point = places[place];
                    const auto towards = normalize3(light.position - point);
                    for (const auto& normal : {towards, normalize3(towards + directionOf(1, 0.3, -0.7))})
                    {
                        const auto expected = irradiance(light, point, normal);
                        const auto found = mean(light, false, point, 6000, &normal);
                        Assert::AreEqual(
                            expected, found, 0.025 * expected + 2e-4,
                            (name + L" at " + std::to_wstring(place) + L": " + std::to_wstring(expected)).c_str(),
                            LINE_INFO()
                        );
                        lit += expected > 0.0;
                    }
                }
                Assert::IsTrue(lit > 0, (name + L" lights some point").c_str(), LINE_INFO());
            }
        }

        TEST_METHOD(aMirroredHullsBouncesAddTheirs)
        {
            for (const auto rectangles : {false, true})
            {
                const auto light = mirroredSpot(rectangles);
                const auto point = pointOf(0.5, -0.5, 0.4);
                const auto normal = normalize3(light.position - point);
                const auto expected = irradiance(light, point, normal);
                const auto direct = mean(light, false, point, 8192, &normal);
                const auto bounced = mean(light, true, point, 8192, &normal);
                // (a short pyramid's bounces are its first three, which come as mirror images)
                Assert::IsTrue(rectangles || bounced > 0.5 * expected, L"bounces", LINE_INFO());
                Assert::AreEqual(expected, direct + bounced, 0.03 * expected, L"together", LINE_INFO());
            }
        }

        TEST_METHOD(aSpheresFluenceIsItsSolidAngles)
        {
            auto light = white(pointOf(0, 1, 0));
            light.radius = static_cast<Float>(0.5);
            const auto sine = 0.5 / 1.25;
            const auto solidAngle = 2.0 * std::numbers::pi * (1.0 - std::sqrt(1.0 - sine * sine));
            const auto found = mean(light, false, pointOf(0, -0.25, 0), 64);
            Assert::AreEqual(solidAngle / (std::numbers::pi * 0.25), found, 1e-3, L"radiance times angle", LINE_INFO());
            Assert::AreEqual(0.0, mean(light, false, pointOf(0, 0.9, 0), 4), L"none inside", LINE_INFO());
        }

        TEST_METHOD(noLightComesFromOutsideTheFogLightsBounds)
        {
            // along rays through the lights' surroundings, each point that a light lights lies on the part of the ray
            // that its bounds leave
            for (auto [name, light] : allLights())
            {
                const auto fogLights = fogLightsOf(light);
                Assert::AreEqual(One<ASizeT>(), fogLights.size(), name.c_str(), LINE_INFO());
                auto inside = 0;
                auto lit = 0;
                for (const auto& ray : someRays(300, 2))
                {
                    auto from = Zero<Float>();
                    auto to = static_cast<Float>(4);
                    const auto reached = fogLights[0].clip(ray, from, to);
                    for (auto step = 0; step < 32; ++step)
                    {
                        const auto distance = static_cast<Float>((step + 0.5) / 8);
                        const auto within = reached && distance > from - static_cast<Float>(1e-3)
                            && distance < to + static_cast<Float>(1e-3);
                        inside += within;
                        const auto point = ray.origin + ray.direction * Float4(distance);
                        Float8 xiX, xiY;
                        sequencePoints2D(sequenceOffset2D(static_cast<UInt_32>(step)), 0, xiX, xiY);
                        const auto fluence = LightFluence::sample(
                            light, false, point, xiX, xiY, sequencePoints1D(One<UInt_32>(), 0), Half<Float>()
                        );
                        if (fluence.factor > Zero<Float>())
                        {
                            ++lit;
                            Assert::IsTrue(within, (name + L" outside its bounds").c_str(), LINE_INFO());
                        }
                    }
                }
                Assert::IsTrue(lit > 0, name.c_str(), LINE_INFO());
                // and the bounds aren't much wider than the light
                Assert::IsTrue(
                    lit > inside / 6, (name + L" " + std::to_wstring(lit) + L" of " + std::to_wstring(inside)).c_str(),
                    LINE_INFO()
                );
            }
        }

        TEST_METHOD(aBeamsEdgeIsAboutTheEmittersShare)
        {
            // across the beam of a small disc behind a larger one: the fluence per that in the middle, whose edge is
            // as soft as the emitter's size makes it
            auto spot = white(pointOf(0, 0, 0));
            SpotLightGeometry geometry{};
            geometry.emitterHalfSize = zeroW(pointOf(0.03, 0.03, 0));
            geometry.shutterHalfSize = zeroW(pointOf(0.1, 0.1, 0));
            geometry.length = static_cast<Float>(0.4);
            spot.spot = geometry;
            const auto fogLights = fogLightsOf(spot);
            // (the spot shines down)
            const auto across = Ray(pointOf(0, -4, 0), directionOf(1, 0, 0));
            const auto middle = mean(spot, false, across.origin, 2048);
            auto between = 0;
            for (auto step = 0; step < 32; ++step)
            {
                const auto distance = static_cast<Float>((step + 0.5) / 20);
                auto from = Zero<Float>();
                auto to = static_cast<Float>(8);
                const auto within = fogLights[0].clip(across, from, to) && distance < to;
                const auto share =
                    within ? static_cast<double>(x1(fogLights[0].sharesAt(across, Float8(distance)))) : 0.0;
                const auto found =
                    mean(spot, false, across.origin + across.direction * Float4(distance), 2048) / middle;
                // (the light falls off along the way too, by 15 % at the edge)
                Assert::AreEqual(share, found, 0.2, std::to_wstring(distance).c_str(), LINE_INFO());
                between += share > 0.1 && share < 0.9;
            }
            Assert::IsTrue(between >= 5, L"a soft edge", LINE_INFO());
        }

        TEST_METHOD(thePowerIsAboutTheLight)
        {
            // along its axis, the power per the squared distance from the fog light's center is the fluence within a
            // factor of three (the picks go by it), of a mirrored hull's bounces too
            auto lights = allLights();
            lights.emplace_back(L"mirrored hull", mirroredSpot(false));
            lights.emplace_back(L"mirrored pyramid", mirroredSpot(true));
            for (const auto& [name, light] : lights)
            {
                for (const auto& fogLight : fogLightsOf(light))
                {
                    const auto axis = light.isSpot() ? light.spot->axis
                        : light.isShape()            ? light.shape->axis
                        : fogLight.frontOnly         ? fogLight.axis
                                                     : directionOf(0.4, -1, 0.3);
                    const auto point = light.position + axis * Float4(static_cast<Float>(6));
                    const auto found = mean(light, fogLight.traced, point, 4096);
                    if (fogLight.traced && light.spot->mirrorImages())
                    {
                        // (all bounces of a short pyramid come as mirror images)
                        Assert::AreEqual(0.0, found, name.c_str(), LINE_INFO());
                        continue;
                    }
                    const auto estimated = estimatedFluence(fogLight, point);
                    Assert::IsTrue(
                        estimated > found / 3 && estimated < 3 * found,
                        (name + L" " + std::to_wstring(estimated) + L" for " + std::to_wstring(found)).c_str(),
                        LINE_INFO()
                    );
                }
            }
        }

        // The fog without samples goes by the fog lights alone: over a sphere around a light, far away, they send what
        // the light does, a mirrored hull's bounces in a cone
        TEST_METHOD(anUnsampledLightSendsWhatTheLightDoes)
        {
            auto lights = allLights();
            lights.emplace_back(L"mirrored hull", mirroredSpot(false));
            lights.emplace_back(L"mirrored pyramid", mirroredSpot(true));
            for (const auto& [name, light] : lights)
            {
                std::vector<UnsampledFogLight> unsampled;
                UnsampledFogLight::add(light, 3, unsampled);
                Assert::IsTrue(!unsampled.empty(), name.c_str(), LINE_INFO());
                constexpr auto Directions = static_cast<ASizeT>(2000);
                auto found = 0.0;
                auto estimated = 0.0;
                auto inside = 0.0;
                for (auto index = Zero<ASizeT>(); index < Directions; ++index)
                {
                    const auto point =
                        light.position + spreadDirection(index, Directions) * Float4(static_cast<Float>(12));
                    auto here = 0.0;
                    for (const auto& [fogLight, share] : unsampled)
                    {
                        Assert::AreEqual(ASizeT{3}, fogLight.index, name.c_str(), LINE_INFO());
                        Assert::IsTrue(!light.isSpot() || fogLight.cone, L"a cone", LINE_INFO());
                        // (its power is per the emittance, not summed over 8 wavelengths)
                        here += 8 * estimatedFluence(fogLight, point) * static_cast<double>(max3(share));
                    }
                    auto itsLight = mean(light, false, point, 16);
                    if (light.isSpot() && light.spot->hasReflector())
                    {
                        itsLight += mean(light, true, point, 16);
                    }
                    estimated += here;
                    found += itsLight;
                    inside += here > 0.0 ? itsLight : 0.0;
                }
                const auto told = name + L" " + std::to_wstring(estimated / found) + L" inside "
                    + std::to_wstring(inside / found);
                // (the mirrored pyramid is 0.7: what its light is close to it, not a cone)
                Assert::IsTrue(estimated > 0.65 * found && estimated < 1.15 * found, told.c_str(), LINE_INFO());
                Assert::IsTrue(inside > 0.9 * found, told.c_str(), LINE_INFO());
            }
        }

        TEST_METHOD(anUnsampledLightTakesItsImagesColour)
        {
            // half of a red and green gobo's light is gone: what is left has its colours' mean
            auto light = spot(0, false);
            const auto lit = [&](const bool gobo)
            {
                std::vector<UnsampledFogLight> unsampled;
                UnsampledFogLight::add(light, 0, unsampled);
                Assert::AreEqual(One<ASizeT>(), unsampled.size(), gobo ? L"with" : L"without", LINE_INFO());
                return unsampled.front().share;
            };
            const auto plain = lit(false);
            Assert::IsTrue(allTrue3(plain == xxxx(plain)), L"no colour of its own", LINE_INFO());
            const auto red = OneX<Float4>();
            const auto green = OneY<Float4>();
            auto image = std::make_unique<HDRImage>(Size2(2, 2));
            (*image)[0] = red;
            (*image)[1] = green;
            (*image)[2] = red;
            (*image)[3] = green;
            light.spot->gobo = std::make_shared<const SpotGobo>(std::move(image));
            light.spot->goboPlane = SpotGoboPlane::Shutter;
            const auto coloured = lit(true) / plain;
            Assert::AreEqual(0.5, static_cast<double>(x(coloured)), 0.2, L"half of the red", LINE_INFO());
            Assert::AreEqual(0.5, static_cast<double>(y(coloured)), 0.2, L"half of the green", LINE_INFO());
            Assert::AreEqual(0.0, static_cast<double>(z(coloured)), 1e-6, L"no blue", LINE_INFO());
        }

        TEST_METHOD(theEstimatedLightInAllDirectionsIsAboutTheLight)
        {
            // Over a sphere around the light: from far away its power, close to it its size too. A spot's cone within a
            // factor of three, the others' light nearly exact far away
            auto lights = allLights();
            lights.emplace_back(L"mirrored hull", mirroredSpot(false));
            lights.emplace_back(L"mirrored pyramid", mirroredSpot(true));
            for (const auto& [name, light] : lights)
            {
                const auto fogLight = fogLightsOf(light).front();
                const auto spot = light.isSpot();
                const auto radius = static_cast<double>(
                    light.isForm()      ? light.form->boundingRadius
                        : light.isShape() ? light.shape->boundingRadius()
                        : light.isBox()   ? length3(light.halfExtents)
                                          : light.radius
                );
                const auto check = [&](const double distance, const double least, const double most)
                {
                    constexpr auto Directions = static_cast<ASizeT>(200);
                    auto found = 0.0;
                    auto estimated = 0.0;
                    for (auto index = Zero<ASizeT>(); index < Directions; ++index)
                    {
                        const auto point = light.position
                            + spreadDirection(index, Directions) * Float4(static_cast<Float>(distance));
                        found += mean(light, false, point, 64);
                        estimated += estimatedFluence(fogLight, point);
                    }
                    const auto ratio = estimated / found;
                    Assert::IsTrue(
                        ratio > least && ratio < most,
                        (name + L" at " + std::to_wstring(distance) + L": " + std::to_wstring(ratio)).c_str(),
                        LINE_INFO()
                    );
                };
                if (spot)
                {
                    check(1.0, 1.0 / 3.0, 3.0);
                    check(10.0, 1.0 / 3.0, 3.0);
                    continue;
                }
                check(20.0, 0.9, 1.05);
                if (radius > 0.0)
                {
                    check(1.5 * radius, 0.55, 1.3);
                }
            }
        }
    };
}
