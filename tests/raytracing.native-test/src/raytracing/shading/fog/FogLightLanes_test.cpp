#include "fog_test_scenes.h"

#include <raytracing/shading/fog/FogLightLanes.h>
#include <raytracing/shading/fog/FogWay.h>

#include <shading.h>

#include <algorithm>
#include <cmath>
#include <limits>
#include <random>
#include <string>
#include <vector>

namespace raytracer::test
{
    TEST_CLASS(FogLightLanesTest)
    {
        // Small and large lights around the origin
        static std::vector<FogLight> someLights(const ASizeT count)
        {
            std::mt19937 random{11};
            std::uniform_real_distribution place{-6.0, 6.0};
            std::uniform_real_distribution size{0.0, 2.0};
            std::vector<FogLight> lights(count);
            for (auto& light : lights)
            {
                const auto px = place(random);
                const auto py = place(random);
                light.center = pointOf(px, py, place(random));
                light.sizeSquared = static_cast<Float>(size(random));
                light.brightness = static_cast<Float>(size(random));
            }
            return lights;
        }

        // What the light brings to the ray by its definition, in many steps even in the angle under which it sees the
        // ray
        static double integral(
            const FogLight& light, const std::vector<FogVolume>& fogs, const Ray& ray, const double distance,
            const double albedo
        )
        {
            constexpr auto Steps = 400;
            const Fog fog(fogs);
            const auto toCenter = zeroW(light.center - ray.origin);
            const auto nearest = static_cast<double>(dot3(toCenter, ray.direction));
            const auto across = toCenter - ray.direction * Float4(static_cast<Float>(nearest));
            const auto offset = std::sqrt(static_cast<double>(dot3(across, across) + light.sizeSquared));
            const auto start = std::atan2(-nearest, offset);
            const auto step = (std::atan2(distance - nearest, offset) - start) / Steps;
            auto sum = 0.0;
            for (auto index = 0; index < Steps; ++index)
            {
                const auto angle = start + (index + 0.5) * step;
                const auto along = static_cast<Float>(nearest + std::tan(angle) * offset);
                const auto point = ray.origin + ray.direction * Float4(along);
                const auto toLight = zeroW(light.center - point);
                const auto length = length3(toLight);
                const auto passed = static_cast<double>(
                    fog.transmittance(ray, along)
                    * fog.transmittance(Ray(point, toLight / Float4(length)), length)
                );
                for (const auto& volume : fogs)
                {
                    sum += densityAt(volume, point) * passed
                        * static_cast<double>(x1(shading::henyeyGreenstein(
                            Float8(static_cast<Float>(-std::sin(angle))), Float8(volume.anisotropy)
                        )));
                }
            }
            return sum * step / offset * albedo * static_cast<double>(light.brightness);
        }

    public:
        // What decides that a light's halo doesn't show must not leave one out that does
        TEST_METHOD(bringsAtMostIsNoLessThanWhatALightBrings)
        {
            const FogLightLanes lights(someLights(64), static_cast<Float>(0.3), One<Float>());
            for (const auto& fogs : {std::vector{mist(4)}, std::vector{groundMist(2, 0.7, 0)},
                                     std::vector{cloud(FogShape::Box, 0.5, 0), mist(10)}})
            {
                const Fog fog(fogs);
                std::mt19937 random{23};
                std::uniform_real_distribution place{-4.0, 4.0};
                auto closest = Zero<Float>();
                for (auto index = 0; index < 200; ++index)
                {
                    const auto px = place(random);
                    const auto py = place(random);
                    const auto pz = place(random);
                    const auto dx = place(random);
                    const auto dy = place(random);
                    const auto ray = Ray(pointOf(px, py, pz), directionOf(dx, dy, place(random)));
                    const FogWay way(fog, ray, static_cast<Float>(15));
                    const auto segments = way.segments();
                    const auto density = FogLightLanes::densityOf(segments);
                    for (auto first = Zero<ASizeT>(); first < lights.size(); first += Float8::SIZE)
                    {
                        const auto most = lights.bringsAtMost(first, ray, density);
                        const auto brings = lights.brings(first, ray, segments);
                        Assert::IsTrue(allTrue(most >= brings), L"the bound", LINE_INFO());
                        closest = std::max(closest, max(brings / max(most, Float8(static_cast<Float>(1e-20)))));
                    }
                }
                // (and is near it for the lights that a ray passes at some distance from its ends)
                Assert::IsTrue(closest > static_cast<Float>(0.7), L"no loose bound", LINE_INFO());
            }
        }

        // What the fog without samples goes by: also where it thins out along the ray, into the sky, on the light's way
        // to it and where a fog lies in another
        TEST_METHOD(estimatesAreAboutTheLightsIntegrals)
        {
            const auto lights = someLights(64);
            const FogLightLanes lanes(lights, One<Float>(), One<Float>());
            const std::vector albedos{static_cast<Float>(0.8), static_cast<Float>(0.8)};
            auto forward = mist(6);
            forward.anisotropy = static_cast<Float>(0.6);
            for (const auto& fogs : {std::vector{mist(4)}, std::vector{forward}, std::vector{groundMist(3, 1.5, -2)},
                                     std::vector{mist(12), cloud(FogShape::Box, 3, 0)}})
            {
                const Fog fog(fogs);
                std::mt19937 random{29};
                std::uniform_real_distribution place{-4.0, 4.0};
                auto worst = 0.0;
                auto allNumbers = true;
                auto rays = 0;
                for (auto index = 0; index < 60; ++index)
                {
                    const auto px = place(random);
                    const auto py = place(random);
                    const auto pz = place(random);
                    const auto dx = place(random);
                    const auto dy = place(random);
                    const auto ray = Ray(pointOf(px, py, pz), directionOf(dx, dy, place(random)));
                    const auto distance = index % 2 == 0 ? 15.0 : 200.0;
                    const FogWay way(fog, ray, static_cast<Float>(distance));
                    const auto segments = way.segments();
                    if (segments.count == Zero<ASizeT>())
                    {
                        continue;
                    }
                    ++rays;
                    auto expected = 0.0;
                    auto estimated = 0.0;
                    for (auto light = Zero<ASizeT>(); light < lanes.size(); ++light)
                    {
                        const auto first = light / Float8::SIZE * Float8::SIZE;
                        expected += integral(lights[light], fogs, ray, distance, 0.8);
                        estimated += static_cast<double>(
                            lanes.estimates(first, ray, fog, way, segments, albedos)[light - first]
                        );
                    }
                    // a NaN never raises the maximum
                    const auto error = std::abs(estimated / expected - 1.0);
                    allNumbers = allNumbers && error == error;
                    worst = std::max(worst, error);
                }
                Assert::IsTrue(allNumbers, L"an estimate that is no number", LINE_INFO());
                Assert::IsTrue(rays > 40 && worst < 0.25, std::to_wstring(worst).c_str(), LINE_INFO());
            }
        }

        TEST_METHOD(lightsWithABeamOrOfSeveralPartsAreNotEstimated)
        {
            auto lights = someLights(16);
            lights[10].frontOnly = true;
            lights[11].parts.count = 2;
            lights[12].photometric = true;
            lights[13].cone = true;
            lights[14].distant = true;
            lights[15].traced = true;
            const FogLightLanes lanes(lights, One<Float>(), One<Float>());
            Assert::AreEqual(ASizeT{10}, lanes.estimatedCount(), L"estimated", LINE_INFO());
            Assert::AreEqual(ASizeT{13}, lanes.guessedCount(), L"guessed where they are faint", LINE_INFO());
            const Fog fog(std::vector{mist(4)});
            const auto ray = Ray(pointOf(-8, 0.2, 0.1), directionOf(1, 0.1, 0));
            const FogWay way(fog, ray, static_cast<Float>(15));
            const std::vector albedos{One<Float>()};
            const auto estimates = lanes.estimates(Float8::SIZE, ray, fog, way, way.segments(), albedos);
            for (auto lane = Zero<ASizeT>(); lane < Float8::SIZE; ++lane)
            {
                Assert::AreEqual(lane < 2, estimates[lane] > Zero<Float>(), std::to_wstring(lane).c_str(), LINE_INFO());
            }
        }

        TEST_METHOD(theSpectrumIsTheSumOfTheLightsSpectra)
        {
            const auto lights = someLights(11);
            FogLightLanes::Spectra spectra;
            for (auto index = Zero<ASizeT>(); index < lights.size(); ++index)
            {
                spectra.push_back(spectral::SpectralVector(static_cast<Float>(index + 1)));
            }
            const FogLightLanes lanes(lights, One<Float>(), One<Float>(), spectra);
            // (the lanes beyond the last light hold none)
            const auto sum = lanes.spectrumOf(Float8::SIZE, Two<Float8>());
            Assert::AreEqual(static_cast<Float>(2 * (9 + 10 + 11)), x1(sum), L"9 to 11", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(10), x1(lanes.spectrumOf(lanes[9])), L"the tenth", LINE_INFO());
        }
    };
}
