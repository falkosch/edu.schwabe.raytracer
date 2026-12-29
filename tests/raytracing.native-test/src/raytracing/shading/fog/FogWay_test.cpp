#include "fog_test_scenes.h"

#include <raytracing/shading/fog/FogWay.h>
#include <raytracing/shading/fog/FormDepth.h>

#include <cmath>
#include <vector>

namespace raytracer::test
{
    TEST_CLASS(FogWayTest)
    {
        TEST_METHOD(knowsTheFogAlongTheRay)
        {
            const std::vector volumes{
                groundMist(4, 1, 0), cloud(FogShape::Box, 1, 0), cloud(FogShape::Ellipsoid, 2, 0)
            };
            const Fog fog(volumes);
            constexpr auto Reach = static_cast<Float>(6);
            for (const auto& ray : someRays(300, 2.5))
            {
                const FogWay way(fog, ray, Reach);
                Assert::IsTrue(way.isFoggy(), L"the mist is everywhere", LINE_INFO());
                Assert::AreEqual(
                    fog.transmittance(ray, Reach), way.transmittance(), static_cast<Float>(1e-5), L"to the end",
                    LINE_INFO()
                );
                const auto distances = Float8(
                    static_cast<Float>(0.1), static_cast<Float>(0.5), One<Float>(), static_cast<Float>(1.5),
                    static_cast<Float>(2.5), static_cast<Float>(3.7), static_cast<Float>(5), static_cast<Float>(5.9)
                );
                const auto passed = way.transmittances(distances);
                auto shares = Zero<Float>();
                for (auto index = Zero<ASizeT>(); index < fog.count(); ++index)
                {
                    const auto densities = way.densities(index, distances);
                    shares += way.shareOf(index);
                    for (auto lane = Zero<ASizeT>(); lane < Float8::SIZE; ++lane)
                    {
                        const auto point = ray.origin + ray.direction * Float4(distances[lane]);
                        const auto expected = densityAt(volumes[index], point);
                        // (within rounding, a point may lie on either side of a hard edge)
                        if (std::abs(expected - static_cast<double>(densities[lane])) > 1e-5)
                        {
                            const auto step = static_cast<Float>(1e-4);
                            const auto beside = ray.origin + ray.direction * Float4(distances[lane] + step);
                            const auto before = ray.origin + ray.direction * Float4(distances[lane] - step);
                            Assert::IsTrue(
                                (densityAt(volumes[index], beside) == 0.0)
                                    != (densityAt(volumes[index], before) == 0.0),
                                L"the density", LINE_INFO()
                            );
                        }
                    }
                }
                Assert::AreEqual(One<Float>(), shares, static_cast<Float>(1e-5), L"all of the depth", LINE_INFO());
                for (auto lane = Zero<ASizeT>(); lane < Float8::SIZE; ++lane)
                {
                    Assert::AreEqual(
                        fog.transmittance(ray, distances[lane]), passed[lane], static_cast<Float>(1e-5), L"on the way",
                        LINE_INFO()
                    );
                }
            }
        }

        TEST_METHOD(knowsTheFogOfAFormAlongTheRay)
        {
            // its density and transmittance are the box's less the ball's
            const Fog fog(std::vector{formCloud(hollowBox(), 0.9)});
            const Fog box(std::vector{cloud(FogShape::Box, 0.9, 0)});
            const Fog ball(std::vector{hollow(0.9)});
            constexpr auto Reach = static_cast<Float>(6);
            auto twice = 0;
            for (const auto& ray : someRays(500, 2.5))
            {
                const FogWay way(fog, ray, Reach);
                const FogWay boxWay(box, ray, Reach);
                const FogWay ballWay(ball, ray, Reach);
                Assert::AreEqual(
                    boxWay.transmittance() / ballWay.transmittance(), way.transmittance(), static_cast<Float>(1e-4),
                    L"to the end", LINE_INFO()
                );
                if (!way.isFoggy())
                {
                    continue;
                }
                twice += ballWay.isFoggy() && ballWay.from() > boxWay.from() && ballWay.to() < boxWay.to() ? 1 : 0;
                Float8 distances;
                for (auto lane = Zero<ASizeT>(); lane < Float8::SIZE; ++lane)
                {
                    distances[lane] = Reach * (static_cast<Float>(lane) + Half<Float>()) / static_cast<Float>(8);
                }
                const auto passed = way.transmittances(distances);
                const auto expected = boxWay.transmittances(distances) / ballWay.transmittances(distances);
                const auto densities = way.densities(0, distances);
                const auto expectedDensities = boxWay.densities(0, distances) - ballWay.densities(0, distances);
                for (auto lane = Zero<ASizeT>(); lane < Float8::SIZE; ++lane)
                {
                    Assert::AreEqual(
                        expected[lane], passed[lane], static_cast<Float>(1e-4), L"on the way", LINE_INFO()
                    );
                    Assert::AreEqual(
                        expectedDensities[lane], densities[lane], static_cast<Float>(1e-5), L"the density", LINE_INFO()
                    );
                }
            }
            Assert::IsTrue(twice > 20, std::to_wstring(twice).c_str(), LINE_INFO());
        }

        // The bounds of the ray's segments, one after the other
        static std::vector<double> boundsOf(const std::vector<FogVolume>& volumes, const Ray& ray, const double reach)
        {
            const Fog fog(volumes);
            const FogWay way(fog, ray, static_cast<Float>(reach));
            const auto segments = way.segments();
            std::vector<double> bounds;
            auto lost = 0.0;
            for (auto segment = Zero<ASizeT>(); segment < segments.count; ++segment)
            {
                const auto from = segments.froms[segment];
                const auto to = segments.tos[segment];
                bounds.push_back(static_cast<double>(from));
                bounds.push_back(static_cast<double>(to));
                Assert::AreEqual(
                    static_cast<double>(fog.transmittance(ray, from) - fog.transmittance(ray, to)),
                    static_cast<double>(segments.losses[segment]), 1e-5, L"what it takes", LINE_INFO()
                );
                Assert::AreEqual(
                    static_cast<double>(fog.transmittance(ray, to) / fog.transmittance(ray, from)),
                    std::exp(-static_cast<double>(segments.depths[segment])), 1e-4, L"its depth", LINE_INFO()
                );
                lost += static_cast<double>(segments.losses[segment]);
            }
            Assert::AreEqual(1.0 - static_cast<double>(way.transmittance()), lost, 1e-5, L"all of it", LINE_INFO());
            return bounds;
        }

        TEST_METHOD(segmentsEndWhereAFogBeginsOrEnds)
        {
            const auto check = [](
                const std::vector<FogVolume>& volumes, const Ray& ray, const std::vector<double>& expected
            )
            {
                const auto found = boundsOf(volumes, ray, 10);
                Assert::AreEqual(expected.size(), found.size(), L"as many", LINE_INFO());
                for (auto index = Zero<ASizeT>(); index < expected.size(); ++index)
                {
                    Assert::AreEqual(expected[index], found[index], 1e-3, L"the bounds", LINE_INFO());
                }
            };
            const auto placed = [](FogVolume volume, const double z, const double radius)
            {
                volume.center = pointOf(0, 0, z);
                volume.orientation = Identity<MFloat4x4>();
                volume.halfExtents = zeroW(Float4(static_cast<Float>(radius)));
                return volume;
            };
            const auto ball = placed(cloud(FogShape::Ellipsoid, 1, 0), 4, 1);
            const auto box = placed(cloud(FogShape::Box, 2, 0), 5, 1);
            const auto behind = placed(cloud(FogShape::Box, 2, 0), 8, 1);
            const auto hollowed = placed(formCloud(hollowBox(), 1), 4, 1);
            const auto ray = Ray(pointOf(0, 0, 0), directionOf(0, 0, 1));
            check({mist(100)}, ray, {0, 10});
            check({ball}, ray, {3, 5});
            check({mist(100), ball}, ray, {0, 3, 3, 5, 5, 10});
            check({ball, box}, ray, {3, 4, 4, 5, 5, 6});
            check({behind, ball}, ray, {3, 5, 7, 9});
            check({hollowed}, ray, {3, 3.2, 4.8, 5});
            check({hollowed, mist(100)}, ray, {0, 3, 3, 3.2, 3.2, 4.8, 4.8, 5, 5, 10});
            check({mist(100), ball}, Ray(pointOf(3, 0, 0), directionOf(0, 0, 1)), {0, 10});
            check({ball}, Ray(pointOf(3, 0, 0), directionOf(0, 0, 1)), {});
        }

        TEST_METHOD(moreSegmentsThanFitEndInTheLast)
        {
            // seven hollow boxes in a haze, each two walls and a gap: 29 segments, those from the 16th on as one
            std::vector volumes{mist(50)};
            for (auto index = 0; index < 7; ++index)
            {
                auto small = formCloud(hollowBox(), 1);
                small.center = pointOf(0, 0, 1 + 1.2 * index);
                small.orientation = Identity<MFloat4x4>();
                small.halfExtents = zeroW(Float4(static_cast<Float>(0.5)));
                volumes.push_back(small);
            }
            const auto bounds = boundsOf(volumes, Ray(pointOf(0, 0, 0), directionOf(0, 0, 1)), 10);
            Assert::AreEqual(Two<ASizeT>() * FogWay::Segments::Capacity, bounds.size(), L"no more", LINE_INFO());
            Assert::AreEqual(0.0, bounds.front(), 1e-3, L"from the start", LINE_INFO());
            Assert::AreEqual(10.0, bounds.back(), 1e-3, L"to the end", LINE_INFO());
            for (auto index = Two<ASizeT>(); index < bounds.size(); index += 2)
            {
                Assert::AreEqual(bounds[index - 1], bounds[index], 1e-3, L"without a gap", LINE_INFO());
            }
        }

        TEST_METHOD(aDenseFormEndsTheWayWhereNothingPasses)
        {
            // 0.2 of the box's wall, then the ball, 1.6 across, then the other wall, the depth 16 after 0.24 of fog
            auto dense = formCloud(hollowBox(), 0.015);
            dense.center = pointOf(0, 0, 3);
            dense.orientation = Identity<MFloat4x4>();
            dense.halfExtents = zeroW(One<Float4>());
            const Fog fog(std::vector{dense});
            const FogWay way(fog, Ray(pointOf(0, 0, 0), directionOf(0, 0, 1)), static_cast<Float>(100));
            Assert::AreEqual(Two<Float>(), way.from(), static_cast<Float>(1e-4), L"from the box", LINE_INFO());
            Assert::AreEqual(
                static_cast<Float>(3.84), way.to(), static_cast<Float>(1e-3), L"in the second wall", LINE_INFO()
            );
        }

        TEST_METHOD(anUnevenFogsTransmittanceFallsAlongTheRayToItsEnd)
        {
            auto wispy = groundMist(2, 1.5, 0);
            wispy.wisps = One<Float>();
            wispy.wispSize = One<Float>();
            auto wispyForm = formCloud(hollowBox(), 1);
            wispyForm.wisps = One<Float>();
            wispyForm.wispSize = Half<Float>();
            const Fog fog(std::vector{wispy, cloud(FogShape::Ellipsoid, 1, 1), wispyForm});
            constexpr auto Reach = static_cast<Float>(5);
            for (const auto& ray : someRays(200, 2))
            {
                const FogWay way(fog, ray, Reach);
                Float8 distances;
                for (auto lane = Zero<ASizeT>(); lane < Float8::SIZE; ++lane)
                {
                    distances[lane] = Reach * static_cast<Float>(lane) / static_cast<Float>(7);
                }
                const auto passed = way.transmittances(distances);
                Assert::AreEqual(One<Float>(), passed[0], static_cast<Float>(1e-6), L"at the start", LINE_INFO());
                Assert::AreEqual(way.transmittance(), passed[7], static_cast<Float>(1e-5), L"at the end", LINE_INFO());
                for (auto lane = One<ASizeT>(); lane < Float8::SIZE; ++lane)
                {
                    Assert::IsTrue(passed[lane] <= passed[lane - 1] + static_cast<Float>(1e-6), L"falls", LINE_INFO());
                }
            }
        }

        TEST_METHOD(theWispsEvenedOutLeaveTheSoftEdge)
        {
            // clouds with wisps and a soft edge let through what the same clouds without wisps do (a volume of wisps
            // counted as even, twice as dense at its edge)
            auto softForm = formCloud(hollowBox(), 1);
            softForm.softness = Half<Float>();
            softForm.formDepth = std::make_shared<const FormDepth>(softForm.form);
            const auto smooth = std::vector{cloud(FogShape::Box, 1, 0.5), cloud(FogShape::Ellipsoid, 1, 1), softForm};
            auto wispy = smooth;
            for (auto& volume : wispy)
            {
                volume.wisps = One<Float>();
                volume.wispSize = Half<Float>();
            }
            const Fog smoothFog(smooth);
            const Fog wispyFog(wispy);
            constexpr auto Reach = static_cast<Float>(5);
            for (const auto& ray : someRays(200, 2))
            {
                const FogWay expected(smoothFog, ray, Reach);
                const FogWay way(wispyFog, ray, Reach);
                const auto distances = Float8(0, 1, 2, 3, 4, 6, 8, 10) * Half<Float8>();
                Assert::IsTrue(
                    allTrue(
                        abs(expected.transmittances(distances) - way.smoothTransmittances(distances))
                        <= Float8(static_cast<Float>(2e-3))
                    ),
                    L"along the ray", LINE_INFO()
                );
                Assert::AreEqual(
                    expected.transmittance(), way.smoothTransmittance(), static_cast<Float>(2e-3), L"in all",
                    LINE_INFO()
                );
            }
        }

        TEST_METHOD(endsWhereNothingPasses)
        {
            const Fog fog(std::vector{mist(0.5)});
            const auto ray = Ray(pointOf(0, 0, 0), directionOf(0, 0, 1));
            const FogWay way(fog, ray, std::numeric_limits<Float>::max());
            Assert::AreEqual(Zero<Float>(), way.from(), L"from the start", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(8), way.to(), static_cast<Float>(1e-4), L"16 / 2", LINE_INFO());
            Assert::AreEqual(Zero<Float>(), way.transmittance(), L"nothing", LINE_INFO());
            const Fog aside(std::vector{cloud(FogShape::Box, 1, 0)});
            const FogWay clear(aside, Ray(pointOf(0, 9, 0), directionOf(0, 0, 1)), static_cast<Float>(100));
            Assert::IsFalse(clear.isFoggy(), L"beside it", LINE_INFO());
            Assert::AreEqual(One<Float>(), clear.transmittance(), L"clear", LINE_INFO());
        }
    };
}
