#include "raytracing_tests.h"

#include <raytracing/shading/LightParts.h>

#include <cmath>
#include <vector>

namespace raytracer::test
{
    TEST_CLASS(LightPartsTest)
    {
    public:
        TEST_METHOD(thePartsStandForTheSurface)
        {
            // points along an L, the upright's three times as large
            std::vector<Float4> points;
            std::vector<Float> areas;
            for (auto index = 0; index < 100; ++index)
            {
                const auto along = static_cast<Float>(index) / static_cast<Float>(100);
                points.push_back(Float4(along, Zero<Float>(), Zero<Float>(), Zero<Float>()));
                areas.push_back(One<Float>());
                points.push_back(Float4(Zero<Float>(), along, Zero<Float>(), Zero<Float>()));
                areas.push_back(static_cast<Float>(3));
            }
            const auto parts = LightParts::of(points, areas);
            Assert::AreEqual(Float8::SIZE, parts.count, L"eight", LINE_INFO());
            Assert::AreEqual(
                One<Float>(), horizontalSum(parts.shares), static_cast<Float>(1e-5), L"all of the light", LINE_INFO()
            );
            // the centers' mean is the surface's, and every point lies near one of them
            const auto means = parts.centers * parts.shares;
            Assert::AreEqual(
                static_cast<Float>(0.495 / 4), horizontalSum(means.soaX), static_cast<Float>(1e-4), L"x", LINE_INFO()
            );
            Assert::AreEqual(
                static_cast<Float>(0.495 * 3 / 4), horizontalSum(means.soaY), static_cast<Float>(1e-4), L"y",
                LINE_INFO()
            );
            for (const auto& point : points)
            {
                const auto offsets = parts.centers - Float3x8(convert<Float3>(point));
                Assert::IsTrue(
                    std::sqrt(min(dot(offsets, offsets))) < static_cast<Float>(0.2), L"near a part", LINE_INFO()
                );
            }
        }

        TEST_METHOD(longShapesHavePartsAlongThem)
        {
            const auto half = [](const double length) { return static_cast<Float>(length); };
            const auto tube = LightParts::along(
                Float4(half(0.1), half(0), half(0), half(0)), Float4(half(0), half(2), half(0), half(0)),
                Float4(half(0), half(0), half(0.1), half(0))
            );
            Assert::AreEqual(Float8::SIZE, tube.count, L"eight", LINE_INFO());
            Assert::AreEqual(half(1.75), max(tube.centers.soaY), half(1e-5), L"the last", LINE_INFO());
            Assert::AreEqual(half(-1.75), min(tube.centers.soaY), half(1e-5), L"the first", LINE_INFO());
            Assert::IsTrue(allTrue(abs(tube.shares - Float8(half(0.125))) < Float8(half(1e-6))), L"alike", LINE_INFO());
            const auto ball = LightParts::along(OneX<Float4>(), OneY<Float4>(), OneZ<Float4>());
            Assert::AreEqual(Zero<ASizeT>(), ball.count, L"a short one: none", LINE_INFO());
        }
    };
}
