#include "fog_test_scenes.h"

#include <raytracing/geometry/forms/Disc.h>
#include <raytracing/geometry/forms/Plane.h>
#include <raytracing/geometry/forms/csg/CSGLayer.h>
#include <raytracing/geometry/forms/meshes/Mesh.h>
#include <raytracing/shading/fog/FogWay.h>
#include <raytracing/shading/fog/FormDepth.h>

#include <algorithm>
#include <cmath>
#include <limits>
#include <string>
#include <vector>

namespace raytracer::test
{
    TEST_CLASS(FogTest)
    {
        static void checkTransmittances(const std::vector<FogVolume>& volumes, const double tolerance)
        {
            const Fog fog(volumes);
            for (const auto& ray : someRays(200, 2.5))
            {
                for (const auto distance : {0.4, 3.0, 20.0})
                {
                    const auto expected = std::exp(-opticalDepthBySteps(volumes, ray, distance));
                    const auto passed = static_cast<double>(fog.transmittance(ray, static_cast<Float>(distance)));
                    Assert::AreEqual(expected, passed, tolerance, L"the integral's", LINE_INFO());
                }
            }
        }

        TEST_METHOD(evenFogTakesLightByBeerAndLambert)
        {
            const Fog fog(std::vector{mist(4)});
            const auto ray = Ray(pointOf(1, 2, 3), directionOf(1, -1, 2));
            Assert::AreEqual(
                std::exp(-0.75), static_cast<double>(fog.transmittance(ray, static_cast<Float>(3))), 1e-6,
                L"e^(-3 / 4)", LINE_INFO()
            );
            Assert::AreEqual(
                Zero<Float>(), fog.transmittance(ray, std::numeric_limits<Float>::max()), L"nothing from far away",
                LINE_INFO()
            );
        }

        TEST_METHOD(transmittanceIsThatOfTheDensitysIntegral)
        {
            checkTransmittances({groundMist(2, 0.5, 0.3)}, 2e-4);
            checkTransmittances({groundMist(2, 30, -1)}, 2e-4);
            checkTransmittances({cloud(FogShape::Box, 1.5, 0)}, 2e-3);
            checkTransmittances({cloud(FogShape::Ellipsoid, 1.5, 0)}, 2e-3);
            auto low = cloud(FogShape::Box, 0.7, 0);
            low.falloffHeight = static_cast<Float>(0.4);
            low.baseHeight = static_cast<Float>(0.5);
            checkTransmittances({low, mist(20), cloud(FogShape::Ellipsoid, 3, 0)}, 2e-3);
        }

        TEST_METHOD(softEdgesPassWhatTheirIntegralDoesOnAverage)
        {
            // the edge's share at 8 places of the ray: near the integral for each ray, without a bias over many
            for (const auto shape : {FogShape::Box, FogShape::Ellipsoid})
            {
                const std::vector volumes{cloud(shape, 0.8, 0.8)};
                const Fog fog(volumes);
                auto worst = 0.0;
                auto sum = 0.0;
                auto count = 0;
                for (const auto& ray : someRays(2000, 2.5))
                {
                    const auto expected = std::exp(-opticalDepthBySteps(volumes, ray, 6.0));
                    if (expected == 1.0)
                    {
                        continue;
                    }
                    const auto passed = static_cast<double>(fog.transmittance(ray, static_cast<Float>(6)));
                    worst = std::max(worst, std::abs(passed - expected));
                    sum += passed - expected;
                    ++count;
                }
                Assert::IsTrue(count > 200, L"rays through it", LINE_INFO());
                Assert::IsTrue(worst < 0.05, std::to_wstring(worst).c_str(), LINE_INFO());
                Assert::AreEqual(0.0, sum / count, 1e-3, L"the bias", LINE_INFO());
            }
        }

        // The box around a volume: all of the fog's points lie in it, and some near each of its sides; none for one that
        // is everywhere or in an infinite form
        TEST_METHOD(boundsAreAroundTheFog)
        {
            Assert::IsFalse(mist(1).bounds().has_value(), L"everywhere", LINE_INFO());
            Assert::IsFalse(formCloud(std::make_shared<const Plane>(), 1).bounds().has_value(), L"a half-space",
                            LINE_INFO());
            Assert::IsFalse(formCloud(nullptr, 1).bounds().has_value(), L"no form", LINE_INFO());
            const auto box = cloud(FogShape::Box, 1, 0);
            const auto ellipsoid = cloud(FogShape::Ellipsoid, 1, 0);
            for (const auto& volume : {box, ellipsoid})
            {
                const auto bounds = volume.bounds();
                Assert::IsTrue(bounds.has_value(), L"bounded", LINE_INFO());
                auto least = Float4(std::numeric_limits<Float>::max());
                auto most = -least;
                constexpr auto Steps = 60;
                for (auto i = 0; i < Steps * Steps * Steps; ++i)
                {
                    const auto place = Float4(
                        static_cast<Float>(i % Steps), static_cast<Float>(i / Steps % Steps),
                        static_cast<Float>(i / Steps / Steps), Zero<Float>()
                    ) / Float4(static_cast<Float>(Steps - 1)) * Two<Float4>() - One<Float4>();
                    const auto point =
                        oneW(volume.center + volume.orientation * zeroW(place * volume.halfExtents)
                             * Float4(static_cast<Float>(0.9999)));
                    if (densityAt(volume, point) > 0.0)
                    {
                        least = min(least, point);
                        most = max(most, point);
                    }
                }
                Assert::IsTrue(allTrue3(bounds->minimum <= least) && allTrue3(bounds->maximum >= most), L"all in it",
                               LINE_INFO());
                Assert::IsTrue(
                    allTrue3(least - bounds->minimum < Float4(static_cast<Float>(0.05)))
                        && allTrue3(bounds->maximum - most < Float4(static_cast<Float>(0.05))),
                    L"close to it", LINE_INFO()
                );
            }
            // a form's is the box's from -1 to 1 it fills, with a margin for the rays' rounding
            const auto formBounds = formCloud(std::make_shared<const Box>(), 1).bounds();
            const auto same = box.bounds();
            Assert::IsTrue(
                allTrue3(abs(formBounds->minimum - same->minimum) < Float4(static_cast<Float>(1e-3)))
                    && allTrue3(abs(formBounds->maximum - same->maximum) < Float4(static_cast<Float>(1e-3))),
                L"a form's", LINE_INFO()
            );
        }

        // that the two fogs let the same pass
        static void checkSame(const Fog& expected, const Fog& actual, const wchar_t* message)
        {
            auto through = 0;
            for (const auto& ray : someRays(400, 2.5))
            {
                for (const auto distance : {0.4, 3.0, 20.0})
                {
                    const auto passed = expected.transmittance(ray, static_cast<Float>(distance));
                    through += passed < One<Float>() ? 1 : 0;
                    Assert::AreEqual(
                        passed, actual.transmittance(ray, static_cast<Float>(distance)), static_cast<Float>(2e-5),
                        message, LINE_INFO()
                    );
                }
            }
            Assert::IsTrue(through > 60, std::to_wstring(through).c_str(), LINE_INFO());
        }

        // with a falloff over the height
        static FogVolume falling(FogVolume volume)
        {
            volume.falloffHeight = static_cast<Float>(0.6);
            volume.baseHeight = static_cast<Float>(0.7);
            return volume;
        }

        TEST_METHOD(aFormHoldsTheFogOfItsShape)
        {
            const std::shared_ptr<const Form> cube = Mesh::buildCubeMesh();
            Assert::IsTrue(cube->isSolid(), L"a closed mesh", LINE_INFO());
            for (const auto falls : {false, true})
            {
                const auto fogOf = [falls](const FogVolume& volume)
                {
                    return Fog(std::vector{falls ? falling(volume) : volume});
                };
                checkSame(
                    fogOf(cloud(FogShape::Box, 0.8, 0)), fogOf(formCloud(std::make_shared<const Box>(), 0.8)), L"a box"
                );
                checkSame(
                    fogOf(cloud(FogShape::Ellipsoid, 0.8, 0)), fogOf(formCloud(std::make_shared<const Sphere>(), 0.8)),
                    L"a sphere"
                );
                auto box = cloud(FogShape::Box, 0.8, 0);
                box.halfExtents = box.halfExtents * extents(cube->getBounding()) * Float4(Half<Float>());
                checkSame(fogOf(box), fogOf(formCloud(cube, 0.8)), L"a mesh");
            }
        }

        TEST_METHOD(aCSGFormHoldsTheFogOfItsParts)
        {
            // what passes the box without the ball, and then the ball, passes the box
            for (const auto falls : {false, true})
            {
                const auto place = [falls](const FogVolume& volume) { return falls ? falling(volume) : volume; };
                checkSame(
                    Fog(std::vector{place(cloud(FogShape::Box, 0.8, 0))}),
                    Fog(std::vector{place(formCloud(hollowBox(), 0.8)), place(hollow(0.8))}), L"box and ball"
                );
            }
        }

        TEST_METHOD(anInfiniteFormHoldsFogAsFarAsTheRay)
        {
            // the half-space behind a plane, which faces +z
            auto behind = formCloud(std::make_shared<const Plane>(), 4);
            behind.orientation = Identity<MFloat4x4>();
            const Fog fog(std::vector{behind});
            const auto from = behind.center + zeroW(pointOf(0, 0, 1));
            const auto passed = [&fog, &from](const Float4& direction, const double distance)
            {
                return static_cast<double>(fog.transmittance(Ray(from, direction), static_cast<Float>(distance)));
            };
            Assert::AreEqual(std::exp(-0.5), passed(directionOf(0, 0, -1), 3), 1e-5, L"two of three", LINE_INFO());
            Assert::AreEqual(1.0, passed(directionOf(0, 0, 1), 3), L"before it", LINE_INFO());
            Assert::AreEqual(
                Zero<Float>(), fog.transmittance(Ray(from, directionOf(1, 0, -1)), std::numeric_limits<Float>::max()),
                L"without an end", LINE_INFO()
            );
        }

        TEST_METHOD(aRayTakesTheFogOfManyParts)
        {
            // more balls in a row than a form's list of spans holds, and more than a ray's way keeps
            for (const auto balls : {5, 20, 30, 50})
            {
                std::vector<CSGLayerOperand> operands;
                for (auto ball = 0; ball < balls; ++ball)
                {
                    TransformInfo transform;
                    transform.scale = Float3(static_cast<Float>(0.25));
                    transform.translation = Float3(static_cast<Float>(ball), Zero<Float>(), Zero<Float>());
                    operands.emplace_back(std::make_unique<const Sphere>(), transform, false);
                }
                auto row = formCloud(std::make_shared<const CSGLayer>(std::move(operands)), 20);
                row.center = pointOf(0, 0, 0);
                row.orientation = Identity<MFloat4x4>();
                row.halfExtents = zeroW(One<Float4>());
                const Fog fog(std::vector{row});
                const auto ray = Ray(pointOf(-1, 0, 0), directionOf(1, 0, 0));
                Assert::AreEqual(
                    std::exp(-0.5 * balls / 20),
                    static_cast<double>(fog.transmittance(ray, static_cast<Float>(100))), 1e-4,
                    std::to_wstring(balls).c_str(), LINE_INFO()
                );
                // up to the middle of the fourth
                Assert::AreEqual(
                    std::exp(-0.5 * 3.5 / 20), static_cast<double>(fog.transmittance(ray, static_cast<Float>(4))),
                    1e-4, L"to the fourth", LINE_INFO()
                );
            }
        }

        // A form's soft edge: a sphere's is an ellipsoid's, a cube's the box's
        TEST_METHOD(aFormsSoftEdgeIsTheShapes)
        {
            const std::vector<std::pair<FogShape, std::shared_ptr<const Form>>> shapes{
                {FogShape::Ellipsoid, std::make_shared<const Sphere>()}, {FogShape::Box, std::make_shared<const Box>()}
            };
            const auto rays = someRays(300, 2);
            for (const auto& [shape, form] : shapes)
            {
                for (const auto softness : {0.3, 1.0})
                {
                    auto soft = formCloud(form, 1);
                    soft.softness = static_cast<Float>(softness);
                    Assert::IsFalse(soft.isSoftEdged(), L"without its depths", LINE_INFO());
                    soft.formDepth = std::make_shared<const FormDepth>(form);
                    Assert::IsTrue(soft.isSoftEdged() && soft.isUneven(), L"with them", LINE_INFO());
                    const Fog fog(std::vector{soft});
                    const Fog expected(std::vector{cloud(shape, 1, softness)});
                    for (const auto& ray : rays)
                    {
                        const auto distance = static_cast<Float>(5);
                        Assert::AreEqual(
                            static_cast<double>(expected.transmittance(ray, distance)),
                            static_cast<double>(fog.transmittance(ray, distance)), 0.01, L"the light", LINE_INFO()
                        );
                    }
                }
            }
        }

        // Without the wisps, their fog is the even one's; a soft edge stays
        TEST_METHOD(smoothTransmittancesLeaveTheWispsOut)
        {
            auto even = std::vector{groundMist(3, 1, 0), cloud(FogShape::Box, 1, 0.5), formCloud(hollowBox(), 2)};
            auto wispy = even;
            for (auto& volume : wispy)
            {
                volume.wisps = static_cast<Float>(0.8);
                volume.wispSize = Half<Float>();
            }
            const Fog evenFog(even);
            const Fog wispyFog(wispy);
            const auto rays = someRays(64, 2);
            for (auto first = Zero<ASizeT>(); first < rays.size(); first += Float8::SIZE)
            {
                Float3x8 origins;
                Float3x8 directions;
                for (auto lane = Zero<ASizeT>(); lane < Float8::SIZE; ++lane)
                {
                    const auto& ray = rays[first + lane];
                    origins.soaX[lane] = x(ray.origin);
                    origins.soaY[lane] = y(ray.origin);
                    origins.soaZ[lane] = z(ray.origin);
                    directions.soaX[lane] = x(ray.direction);
                    directions.soaY[lane] = y(ray.direction);
                    directions.soaZ[lane] = z(ray.direction);
                }
                const auto distances = Float8(static_cast<Float>(4));
                const auto expected = evenFog.transmittances(origins, directions, distances);
                const auto smooth = wispyFog.smoothTransmittances(origins, directions, distances);
                Assert::IsTrue(
                    allTrue(abs(expected - smooth) <= Float8(static_cast<Float>(1e-6))), L"even", LINE_INFO()
                );
            }
        }

        // Fogs without bounds are as thick as they are long: only those with a middle have a depth across
        TEST_METHOD(knowsHowThickItsVolumesAre)
        {
            const Fog fog(std::vector{mist(3), cloud(FogShape::Box, 2, 0), groundMist(3, 1, 0)});
            Assert::AreEqual(Zero<Float>(), fog.depthAcross(0), L"everywhere", LINE_INFO());
            Assert::AreEqual(
                static_cast<Float>(0.7), fog.depthAcross(1), static_cast<Float>(1e-6), L"a box", LINE_INFO()
            );
            const auto across = Ray(pointOf(-20, 1, -0.4), directionOf(1, 0, 0));
            Assert::AreEqual(
                Zero<Float>(), FogWay(Fog(std::vector{mist(100)}), across, One<Float>()).denseness(), L"thin",
                LINE_INFO()
            );
            const Fog dense(std::vector{mist(1)});
            Assert::AreEqual(
                One<Float>(), FogWay(dense, across, static_cast<Float>(3)).denseness(), L"dense", LINE_INFO()
            );
        }

        TEST_METHOD(eightRaysPassWhatEachDoes)
        {
            auto wispy = groundMist(3, 1, 0);
            wispy.wisps = static_cast<Float>(0.8);
            wispy.wispSize = One<Float>();
            auto wispyForm = formCloud(hollowBox(), 1);
            wispyForm.wisps = Half<Float>();
            const Fog fog(std::vector{
                wispy, cloud(FogShape::Box, 1, 0.5), cloud(FogShape::Ellipsoid, 2, 0), formCloud(hollowBox(), 2),
                wispyForm
            });
            const auto rays = someRays(64, 2);
            for (auto first = Zero<ASizeT>(); first < rays.size(); first += Float8::SIZE)
            {
                Float3x8 origins;
                Float3x8 directions;
                Float8 distances;
                for (auto lane = Zero<ASizeT>(); lane < Float8::SIZE; ++lane)
                {
                    const auto& ray = rays[first + lane];
                    origins.soaX[lane] = x(ray.origin);
                    origins.soaY[lane] = y(ray.origin);
                    origins.soaZ[lane] = z(ray.origin);
                    directions.soaX[lane] = x(ray.direction);
                    directions.soaY[lane] = y(ray.direction);
                    directions.soaZ[lane] = z(ray.direction);
                    distances[lane] = static_cast<Float>(lane + 1);
                }
                const auto passed = fog.transmittances(origins, directions, distances);
                for (auto lane = Zero<ASizeT>(); lane < Float8::SIZE; ++lane)
                {
                    Assert::AreEqual(
                        fog.transmittance(rays[first + lane], distances[lane]), passed[lane], static_cast<Float>(1e-5),
                        L"the ray's own", LINE_INFO()
                    );
                }
            }
        }

        TEST_METHOD(wispsKeepTheMeanAndStayWithinTheirRange)
        {
            auto wispy = mist(1);
            wispy.wisps = One<Float>();
            wispy.wispSize = static_cast<Float>(0.5);
            const Fog fog(std::vector{wispy});
            auto sum = 0.0;
            auto squares = 0.0;
            auto count = 0;
            for (const auto& ray : someRays(4000, 20))
            {
                const auto shares = fog.unevenShares(0, Float3x8(convert<Float3>(ray.origin)));
                const auto share = static_cast<double>(x1(shares));
                Assert::IsTrue(share >= 0.0 && share <= 2.0, L"from nothing to twice", LINE_INFO());
                sum += share;
                squares += share * share;
                ++count;
            }
            const auto mean = sum / count;
            Assert::AreEqual(1.0, mean, 0.04, L"the mean", LINE_INFO());
            const auto deviation = std::sqrt(squares / count - mean * mean);
            Assert::IsTrue(deviation > 0.3 && deviation < 0.6, std::to_wstring(deviation).c_str(), LINE_INFO());
        }

        TEST_METHOD(wispsPassWhatTheirDepthDoesOnAverage)
        {
            // rays from 1 to 100 wisps long, each many times beside itself: other shifts of the places on it
            for (const auto wisps : {1.0, 3.0, 10.0, 30.0, 100.0})
            {
                for (const auto depth : {1.0, 2.0})
                {
                    auto wispy = mist(wisps / depth);
                    wispy.wisps = One<Float>();
                    wispy.wispSize = One<Float>();
                    const Fog fog(std::vector{wispy});
                    const auto distance = static_cast<Float>(wisps);
                    const auto parts = static_cast<ASizeT>(8 * wisps) + 32;
                    auto expected = 0.0;
                    auto passed = 0.0;
                    for (const auto& ray : someRays(400, 20))
                    {
                        const auto origin = Float3x8(convert<Float3>(ray.origin));
                        const auto direction = Float3x8(convert<Float3>(ray.direction));
                        const auto step = distance / static_cast<Float>(8 * parts);
                        auto sum = 0.0;
                        for (auto part = Zero<ASizeT>(); part < parts; ++part)
                        {
                            const auto places = (Float8(static_cast<Float>(8 * part))
                                + Float8(
                                    static_cast<Float>(0.5), static_cast<Float>(1.5), static_cast<Float>(2.5),
                                    static_cast<Float>(3.5), static_cast<Float>(4.5), static_cast<Float>(5.5),
                                    static_cast<Float>(6.5), static_cast<Float>(7.5)
                                )) * Float8(step);
                            sum += static_cast<double>(
                                horizontalSum(fog.unevenShares(0, multiplyAdd(direction, places, origin)))
                            );
                        }
                        expected += std::exp(-depth * sum / static_cast<double>(8 * parts));
                        for (auto beside = 0; beside < 32; ++beside)
                        {
                            const auto moved = ray.origin
                                + Float4(static_cast<Float>(1e-4) * static_cast<Float>(beside)) * OneX<Float4>();
                            passed += static_cast<double>(fog.transmittance(Ray(moved, ray.direction), distance)) / 32;
                        }
                    }
                    const auto label = std::to_wstring(wisps) + L" wisps, depth " + std::to_wstring(depth) + L": "
                        + std::to_wstring(passed / expected);
                    Logger::WriteMessage((label + L"\n").c_str());
                    Assert::AreEqual(1.0, passed / expected, 0.01, label.c_str(), LINE_INFO());
                }
            }
        }

        TEST_METHOD(distancesAtInvertTheOpticalDepth)
        {
            auto low = cloud(FogShape::Box, 0.7, 0);
            low.falloffHeight = static_cast<Float>(0.4);
            low.baseHeight = static_cast<Float>(0.8);
            for (const auto& volume : {mist(3), groundMist(2, 0.5, 0.3), groundMist(2, 30, -1), low})
            {
                const Fog fog(std::vector{volume});
                const auto& lanes = fog.lanesOf(0);
                for (const auto& ray : someRays(200, 1.5))
                {
                    const auto heights = Float8(y(ray.origin));
                    const auto slopes = Float8(y(ray.direction));
                    const auto part = lanes.cross(
                        Float3x8(convert<Float3>(ray.origin)), Float3x8(convert<Float3>(ray.direction)),
                        Float8(static_cast<Float>(5))
                    );
                    const auto depth = x1(lanes.opticalDepths(heights, slopes, part));
                    if (!(depth > static_cast<Float>(1e-3)))
                    {
                        continue;
                    }
                    const auto distances =
                        lanes.distancesAt(heights, slopes, part.from, Float8(depth * Half<Float>()));
                    const auto half = lanes.opticalDepths(heights, slopes, FogStretch{part.from, distances});
                    Assert::AreEqual(
                        One<Float>(), x1(half) / (depth * Half<Float>()), static_cast<Float>(5e-3), L"half the depth",
                        LINE_INFO()
                    );
                }
            }
        }

        TEST_METHOD(onlyVisibleVolumesCount)
        {
            auto flat = cloud(FogShape::Box, 1, 0);
            flat.halfExtents = Float4(One<Float>(), Zero<Float>(), One<Float>(), Zero<Float>());
            // (a disc is no solid)
            const Fog fog(std::vector{
                mist(std::numeric_limits<double>::infinity()), flat, mist(0), cloud(FogShape::Form, 1, 0),
                formCloud(std::make_shared<const Disc>(), 1), mist(5)
            });
            Assert::AreEqual(One<ASizeT>(), fog.count(), L"one of them", LINE_INFO());
            Assert::AreEqual(static_cast<Float>(5), fog.volume(0).distance, L"the last", LINE_INFO());
        }
    };
}
