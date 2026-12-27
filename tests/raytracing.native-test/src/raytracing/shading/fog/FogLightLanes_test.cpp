#include "fog_test_scenes.h"

#include <raytracing/shading/fog/FogLightLanes.h>
#include <raytracing/shading/fog/FogWay.h>

#include <random>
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
    };
}
