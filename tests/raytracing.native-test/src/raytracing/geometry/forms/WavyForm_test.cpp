#include "raytracing_tests.h"

#include "form_ray_checks.h"

#include <raytracing/common/float_array.h>
#include <raytracing/geometry/forms/Box.h>
#include <raytracing/geometry/forms/CappedCone.h>
#include <raytracing/geometry/forms/Disc.h>
#include <raytracing/geometry/forms/Plane.h>
#include <raytracing/geometry/forms/Sphere.h>
#include <raytracing/geometry/forms/WavyForm.h>
#include <raytracing/geometry/transform_matrix.h>
#include <raytracing/scene/SceneObject.h>

#include <cmath>
#include <functional>
#include <memory>
#include <optional>

namespace raytracer::test
{
    TEST_CLASS(WavyFormTest)
    {
        // A ray that shows even the smallest waves by their height
        static RayCast fine(const Float4& origin, const Float4& direction, const Int orientation = 0)
        {
            auto ray = culledRayCast(origin, normalize3(direction), orientation);
            ray.width = static_cast<Float>(1e-6);
            ray.maxDistance = static_cast<Float>(400);
            return ray;
        }

        static std::shared_ptr<const WaterWaves> waves(const Float wind, const Float fetch)
        {
            WaveConditions conditions;
            conditions.wind = wind;
            conditions.fetch = fetch;
            return std::make_shared<const WaterWaves>(conditions);
        }

        static std::unique_ptr<WavyForm> wavy(
            std::unique_ptr<const Form> body, const std::shared_ptr<const WaterWaves>& waves,
            const MFloat4x4& modelMatrix = Identity<MFloat4x4>()
        )
        {
            const auto top = WavyForm::topOf(*body, modelMatrix);
            Assert::IsTrue(top.has_value(), L"a level top", LINE_INFO());
            return std::make_unique<WavyForm>(std::move(body), *top, waves, modelMatrix);
        }

        static std::unique_ptr<WavyForm> sea(const std::shared_ptr<const WaterWaves>& waves)
        {
            return wavy(std::make_unique<Plane>(OneW<Float4>(), OneY<Float4>()), waves);
        }

        // (the ray takes its steps from one place of the water to the next, not each anew: the ripples may differ a
        // bit)
        static void assertNear(const Float4& expected, const Float4& actual)
        {
            Assert::AreEqual(Zero<Float>(), length3(expected - actual), static_cast<Float>(0.02), L"its normal",
                             LINE_INFO());
        }

        // The first change of a ray's side of the water at least a little ahead, by small steps
        static Float bruteForce(const WaterWaves& waves, const RayCast& ray, const Float reach, const Float step)
        {
            const auto over = [&](const Float distance)
            {
                const auto place = point(ray.ray, distance);
                return y(place) - w(waves.at(place, static_cast<Float>(8e-6)));
            };
            const auto first = over(Zero<Float>()) > Zero<Float>();
            for (auto distance = step; distance < reach; distance += step)
            {
                if ((over(distance) > Zero<Float>()) != first)
                {
                    auto low = distance - step;
                    auto high = distance;
                    for (auto halving = 0; halving < 20; ++halving)
                    {
                        const auto middle = Half<Float>() * (low + high);
                        ((over(middle) > Zero<Float>()) == first ? low : high) = middle;
                    }
                    return high;
                }
            }
            return reach;
        }

    public:
        // Rays from over and under the water, steep and grazing ones, meet it where small steps find it
        TEST_METHOD(raysMeetTheWaves)
        {
            const auto water = waves(static_cast<Float>(6), static_cast<Float>(60));
            const auto form = sea(water);
            const auto highest = water->highest();
            auto met = 0;
            auto missed = 0;
            std::wstring which;
            for (const auto slope : floatArray({-3.0, -0.6, -0.15, -0.05, 0.03, 0.2, 1.5}))
            {
                for (auto index = 0; index < 8; ++index)
                {
                    const auto angle = static_cast<Float>(0.7 * index);
                    const auto direction = normalize3(
                        Float4(vectorization::cos(angle), slope, vectorization::sin(angle), Zero<Float>())
                    );
                    const auto start = slope < Zero<Float>() ? Two<Float>() * highest : -Two<Float>() * highest;
                    const auto ray = fine(
                        Float4(static_cast<Float>(3.1 * index), start, static_cast<Float>(-1.7 * index), One<Float>()),
                        direction
                    );
                    const auto reach = static_cast<Float>(4) * highest / vectorization::abs(y(direction));
                    const auto expected = bruteForce(*water, ray, reach, static_cast<Float>(0.004));
                    FacetIntersection hit;
                    const auto distance = form->findNearestIntersection(ray, nullptr, hit);
                    // (a step may miss the tip of a crest)
                    if (vectorization::abs(distance - expected) < static_cast<Float>(0.01))
                    {
                        ++met;
                        const auto slopes = zeroW(water->at(hit.vertex, static_cast<Float>(8e-6)));
                        assertNear(normalize3(OneY<Float4>() - slopes), hit.surfaceNormal);
                        assertDirection(OneY<Float4>(), hit.smoothedNormal, L"the still water's");
                    }
                    else
                    {
                        ++missed;
                        which += L" slope " + std::to_wstring(slope) + L": " + std::to_wstring(distance) + L" for "
                            + std::to_wstring(expected);
                    }
                }
            }
            Assert::IsTrue(missed <= 1 && met >= 55, which.c_str(), LINE_INFO());
        }

        // A pool's walls end at the water, which may be over its rim
        TEST_METHOD(aPoolsWallsReachUpToTheWaves)
        {
            const auto water = waves(static_cast<Float>(7), static_cast<Float>(40));
            const auto pool = wavy(std::make_unique<Box>(), water);
            auto higher = 0;
            auto lower = 0;
            for (auto index = 0; index < 40; ++index)
            {
                const auto z = static_cast<Float>(-0.95 + 0.0475 * index);
                const auto height = w(water->at(Float4(One<Float>(), One<Float>(), z, One<Float>()), 0));
                for (const auto offset : floatArray({-0.004, 0.004}))
                {
                    // level, from outside
                    const auto level = One<Float>() + height + offset;
                    const auto ray = fine(
                        Float4(static_cast<Float>(3), level, z, One<Float>()), -OneX<Float4>(), NegativeOne<Int>()
                    );
                    FacetIntersection hit;
                    const auto distance = pool->findNearestIntersection(ray, nullptr, hit);
                    const auto onWall = vectorization::abs(distance - Two<Float>()) < static_cast<Float>(1e-4);
                    Assert::AreEqual(offset < Zero<Float>(), onWall, L"the wall", LINE_INFO());
                    if (onWall)
                    {
                        assertDirection(OneX<Float4>(), hit.surfaceNormal, L"outwards");
                    }
                    ++(height > Zero<Float>() ? higher : lower);
                }
            }
            Assert::IsTrue(higher > 0 && lower > 0, L"over and under the rim", LINE_INFO());
            const auto bounds = pool->getBounding();
            Assert::AreEqual(
                One<Float>() + water->highest(), y(bounds.maximum), static_cast<Float>(1e-5), L"its bounds",
                LINE_INFO()
            );
            Assert::AreEqual(NegativeOne<Float>(), y(bounds.minimum), static_cast<Float>(1e-5), L"its ground",
                             LINE_INFO());
        }

        // From where a ray meets it, it goes on: up into the open without meeting the place again, down to the ground
        TEST_METHOD(raysGoOnFromTheWaves)
        {
            const auto water = waves(static_cast<Float>(5), static_cast<Float>(30));
            const auto pool = wavy(std::make_unique<CappedCone>(One<Float>(), One<Float>()), water);
            for (auto index = 0; index < 60; ++index)
            {
                const auto x = static_cast<Float>(-0.6 + 0.02 * index);
                const auto z = static_cast<Float>(0.3 - 0.011 * index);
                const auto hit = nearestHit(
                    *pool, fine(Float4(x, static_cast<Float>(3), z, One<Float>()), Float4(
                        static_cast<Float>(0.05), NegativeOne<Float>(), static_cast<Float>(0.03), Zero<Float>()
                    ), NegativeOne<Int>())
                );
                const auto from = [&](const Float4& direction, const Int orientation)
                {
                    auto ray = rayCastFrom(*pool, hit.msVertex, normalize3(direction), orientation);
                    FacetIntersection next;
                    const auto distance = pool->findNearestIntersection(ray, &hit, next);
                    return outOfReach(ray, distance) ? std::optional<Float4>() : next.msVertex;
                };
                Assert::IsFalse(from(Float4(static_cast<Float>(0.4), One<Float>(), Zero<Float>(), Zero<Float>()), -1)
                                    .has_value(), L"up", LINE_INFO());
                Assert::IsFalse(from(Float4(static_cast<Float>(0.4), One<Float>(), Zero<Float>(), Zero<Float>()), 0)
                                    .has_value(), L"up, seeing both sides", LINE_INFO());
                const auto ground = from(-OneY<Float4>(), One<Int>());
                Assert::IsTrue(ground.has_value(), L"down", LINE_INFO());
                Assert::AreEqual(NegativeOne<Float>(), y(*ground), static_cast<Float>(1e-4), L"its ground",
                                 LINE_INFO());
            }
        }

        // What a CSG node takes are the same places
        TEST_METHOD(itsSpansAreItsHits)
        {
            const auto water = waves(static_cast<Float>(7), static_cast<Float>(25));
            const auto pool = wavy(std::make_unique<Box>(), water);
            for (auto index = 0; index < 200; ++index)
            {
                const auto turn = static_cast<Float>(2.4 * index);
                const auto origin = Float4(
                    static_cast<Float>(1.7) * vectorization::cos(turn),
                    static_cast<Float>(-1.5 + 0.02 * index), static_cast<Float>(1.7) * vectorization::sin(turn),
                    One<Float>()
                );
                const auto towards = Float4(
                    static_cast<Float>(0.004 * index - 0.4), static_cast<Float>(0.9 - 0.004 * index),
                    static_cast<Float>(0.3), One<Float>()
                );
                for (const auto orientation : {-1, 0, 1})
                {
                    const auto ray = fine(origin, towards - origin, orientation);
                    Assert::AreEqual(
                        nearestDistance(*pool, ray), firstSeenSpanBound(*pool, ray), static_cast<Float>(2e-3),
                        L"the same", LINE_INFO()
                    );
                }
            }
        }

        // The waves lie in the scene: a scaled and turned form has them at the same places
        TEST_METHOD(theyLieInTheScene)
        {
            const auto water = waves(static_cast<Float>(6), static_cast<Float>(50));
            SceneObject large("pool");
            large.setForm(std::make_unique<Box>());
            large.scale(Float3(static_cast<Float>(4), static_cast<Float>(0.5), static_cast<Float>(3)));
            large.rotate(Float3(Zero<Float>(), static_cast<Float>(35), Zero<Float>()));
            large.translate(Float3(One<Float>(), static_cast<Float>(-0.5), Two<Float>()));
            large.setForm(wavy(std::make_unique<Box>(), water, transformMatrix(large.getTransform())));
            const auto form = sea(water);
            for (auto index = 0; index < 30; ++index)
            {
                const auto ray = fine(
                    Float4(static_cast<Float>(-1 + 0.1 * index), Two<Float>(), static_cast<Float>(1 + 0.06 * index),
                           One<Float>()),
                    Float4(static_cast<Float>(0.2), NegativeOne<Float>(), static_cast<Float>(-0.1), Zero<Float>()), -1
                );
                SceneIntersection hit;
                const auto distance = large.findNearestIntersection(ray, nullptr, hit);
                const auto expected = nearestHit(*form, ray);
                Assert::AreEqual(nearestDistance(*form, ray), distance, static_cast<Float>(1e-3), L"where",
                                 LINE_INFO());
                assertNear(expected.surfaceNormal, hit.surfaceNormal);
                assertDirection(OneY<Float4>(), hit.smoothedNormal, L"the still water's");
            }
        }

        TEST_METHOD(onlyLevelTopsHaveWaves)
        {
            const auto identity = Identity<MFloat4x4>();
            const auto topOf = [&](const Form& form) { return WavyForm::topOf(form, identity); };
            Assert::IsTrue(topOf(Box{}).has_value(), L"a box", LINE_INFO());
            Assert::IsTrue(topOf(Disc{})->kind == LevelTop::Kind::Sheet, L"a disc", LINE_INFO());
            Assert::IsTrue(topOf(CappedCone{One<Float>(), One<Float>()}).has_value(), L"a cylinder", LINE_INFO());
            Assert::IsFalse(topOf(CappedCone{One<Float>(), Zero<Float>()}).has_value(), L"no cone", LINE_INFO());
            Assert::IsFalse(topOf(Sphere{}).has_value(), L"no sphere", LINE_INFO());
            Assert::IsFalse(topOf(Plane(OneW<Float4>(), OneX<Float4>())).has_value(), L"no wall", LINE_INFO());
        }

        // Still water is its form
        TEST_METHOD(withoutWindItIsFlat)
        {
            const auto pool = wavy(std::make_unique<Box>(), waves(Zero<Float>(), static_cast<Float>(30)));
            const auto box = Box();
            for (auto index = 0; index < 50; ++index)
            {
                const auto ray = fine(
                    Float4(static_cast<Float>(-2 + 0.08 * index), static_cast<Float>(2.5), static_cast<Float>(0.2),
                           One<Float>()),
                    Float4(static_cast<Float>(0.5 - 0.02 * index), NegativeOne<Float>(), static_cast<Float>(0.1),
                           Zero<Float>()), index % 3 - 1
                );
                Assert::AreEqual(nearestDistance(box, ray), nearestDistance(*pool, ray), static_cast<Float>(1e-4),
                                 L"the same", LINE_INFO());
            }
        }
    };
}
