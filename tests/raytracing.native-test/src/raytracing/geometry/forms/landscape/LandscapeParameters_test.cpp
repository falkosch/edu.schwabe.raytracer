#include "raytracing_tests.h"

#include "raytracing/geometry/forms/landscape/LandscapeParameters.h"

#include <functional>
#include <vector>

namespace raytracer::test
{
    TEST_CLASS(LandscapeParametersTest)
    {
        TEST_METHOD(comparesEveryMember)
        {
            LandscapeParameters parameters;
            parameters.clearings.push_back(
                {.outline = {Float2(Zero<Float>()), Float2(One<Float>()), Float2(Zero<Float>(), One<Float>())}}
            );
            const std::vector<std::function<void(LandscapeParameters&)>> changes{
                [](auto& p) { p.seed = 2; },
                [](auto& p) { p.size = Float2(static_cast<Float>(10), static_cast<Float>(11)); },
                [](auto& p) { p.height += One<Float>(); },
                [](auto& p) { p.featureSize += One<Float>(); },
                [](auto& p) { p.roughness += static_cast<Float>(0.1); },
                [](auto& p) { p.ridges += static_cast<Float>(0.1); },
                [](auto& p) { p.warp += static_cast<Float>(0.1); },
                [](auto& p) { p.edge += One<Float>(); },
                [](auto& p) { p.erosion += One<Float>(); },
                [](auto& p) { p.steepest += One<Float>(); },
                [](auto& p) { p.depth += One<Float>(); },
                [](auto& p) { p.resolution += 1u; },
                [](auto& p) { p.clearings.clear(); },
                [](auto& p) { p.clearings[0].outline[1] = Float2(One<Float>(), Zero<Float>()); },
                [](auto& p) { p.clearings[0].outline.push_back(Zero<Float2>()); },
                [](auto& p) { p.clearings[0].margin = One<Float>(); },
                [](auto& p) { p.clearings[0].blend = One<Float>(); },
                [](auto& p) { p.clearings[0].height = Zero<Float>(); }
            };
            Assert::IsTrue(parameters == LandscapeParameters(parameters), L"a copy", LINE_INFO());
            for (const auto& change : changes)
            {
                auto changed = parameters;
                change(changed);
                Assert::IsFalse(changed == parameters, L"a changed member", LINE_INFO());
            }
        }
    };
}
