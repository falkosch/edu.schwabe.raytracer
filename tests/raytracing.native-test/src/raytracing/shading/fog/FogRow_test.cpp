#include "fog_test_scenes.h"

#include <raytracing/shading/fog/FogRow.h>
#include <raytracing/shading/fog/FogWay.h>
#include <raytracing/shading/spectral/spectrum.h>

#include <cmath>
#include <limits>
#include <numbers>
#include <string>
#include <tuple>
#include <vector>

namespace raytracer::test
{
    TEST_CLASS(FogRowTest)
    {
        static FogLight pointLight(const Float4& position)
        {
            FogLight light;
            light.center = position;
            light.power = static_cast<Float>(2);
            return light;
        }

        // The light that the fog along the ray scatters by its description, by many steps; of the light's way to the
        // ray through the fog as much as the row takes (FogWay::denseness)
        static double
        scattered(const Fog& fog, const FogWay& way, const Ray& ray, const FogLight& light, const double g)
        {
            constexpr auto Steps = 5000;
            const auto length = static_cast<double>(way.to() - way.from());
            auto sum = 0.0;
            for (auto step = 0; step < Steps; ++step)
            {
                const auto t = static_cast<double>(way.from()) + (step + 0.5) * length / Steps;
                const auto point = ray.origin + ray.direction * Float4(static_cast<Float>(t));
                auto power = static_cast<double>(light.power);
                auto cosine = static_cast<double>(dot3(light.axis, ray.direction));
                auto towards = light.axis;
                auto distance = std::numeric_limits<Float>::max();
                if (!light.distant)
                {
                    const auto toLight = light.center - point;
                    const auto squared = static_cast<double>(dot3(toLight, toLight));
                    power /= squared;
                    cosine = static_cast<double>(dot3(toLight, ray.direction)) / std::sqrt(squared);
                    distance = length3(toLight);
                    towards = toLight / Float4(distance);
                }
                const auto passed = static_cast<double>(fog.transmittance(Ray(point, towards), distance));
                power *= 1.0 + static_cast<double>(way.denseness()) * (passed - 1.0);
                const auto phase = (1.0 - g * g)
                    / (4.0 * std::numbers::pi * std::pow(1.0 + g * g - 2.0 * g * cosine, 1.5));
                for (auto index = Zero<ASizeT>(); index < fog.count(); ++index)
                {
                    sum += densityAt(fog.volume(index), point) * 0.5 * phase * power
                        * static_cast<double>(x1(way.transmittances(Float8(static_cast<Float>(t)))));
                }
            }
            return sum * length / Steps;
        }

    public:
        TEST_METHOD(sumIsAboutTheScatteredLight)
        {
            auto forward = mist(5);
            forward.anisotropy = static_cast<Float>(0.6);
            const std::vector<Float> albedos{Half<Float>()};
            FogLight sun;
            sun.distant = true;
            sun.axis = directionOf(0.4, 1, -0.2);
            sun.power = static_cast<Float>(3);
            for (const auto& [volume, g, light] :
                 {std::tuple{mist(5), 0.0, pointLight(pointOf(0.4, 1.2, 0.3))},
                  std::tuple{forward, 0.6, pointLight(pointOf(0.4, 1.2, 0.3))},
                  std::tuple{groundMist(3, 1, 0), 0.0, pointLight(pointOf(0.4, 1.2, 0.3))},
                  std::tuple{mist(1), 0.0, sun}, std::tuple{forward, 0.6, sun}})
            {
                const Fog fog(std::vector{volume});
                for (const auto& ray : someRays(20, 2))
                {
                    const FogWay way(fog, ray, static_cast<Float>(7));
                    const FogRow row(light, fog, way, way.segments(), ray, albedos, way.denseness());
                    const auto expected = scattered(fog, way, ray, light, g);
                    Assert::AreEqual(
                        expected, static_cast<double>(row.sum), 0.12 * expected, L"8 strata's", LINE_INFO()
                    );
                }
            }
        }

        TEST_METHOD(placesCoverTheRaysPartEvenlyByTheirSteps)
        {
            const Fog fog(std::vector{mist(50)});
            const std::vector<Float> albedos{One<Float>()};
            FogLight sun;
            sun.distant = true;
            sun.axis = directionOf(0, 1, 0);
            sun.power = One<Float>();
            for (const auto& light : {pointLight(pointOf(0.4, 1.2, 0.3)), sun})
            {
                const auto ray = Ray(pointOf(0.1, 0, -2), directionOf(0.1, 0.2, 1));
                const FogWay way(fog, ray, static_cast<Float>(6));
                const FogRow row(light, fog, way, way.segments(), ray, albedos, way.denseness());
                // the strata side by side, a lane each, one beginning where the one before it ends
                Assert::AreEqual(FogRow::EvenStrata, row.strata, L"a ray without a jump", LINE_INFO());
                FogRow::Lanes lanes;
                for (auto lane = Zero<ASizeT>(); lane < Float8::SIZE; ++lane)
                {
                    lanes.set(lane, row, lane);
                }
                const auto begins = lanes.at(Zero<Float8>()).distances;
                const auto ends = lanes.at(One<Float8>()).distances;
                Assert::AreEqual(Zero<Float>(), begins[0], static_cast<Float>(1e-3), L"begins", LINE_INFO());
                Assert::AreEqual(static_cast<Float>(6), ends[7], static_cast<Float>(1e-2), L"ends", LINE_INFO());
                for (auto lane = One<ASizeT>(); lane < Float8::SIZE; ++lane)
                {
                    Assert::AreEqual(ends[lane - 1], begins[lane], static_cast<Float>(1e-2), L"in turn", LINE_INFO());
                }
                auto length = 0.0;
                constexpr auto Blocks = 512;
                for (auto block = 0; block < Blocks; ++block)
                {
                    Float8 variables;
                    for (auto lane = Zero<ASizeT>(); lane < Float8::SIZE; ++lane)
                    {
                        variables[lane] = static_cast<Float>((block + 0.5) / Blocks);
                    }
                    length += static_cast<double>(horizontalSum(lanes.at(variables).steps)) / Blocks;
                }
                Assert::AreEqual(6.0, length, 0.02, L"the steps' integral is the way", LINE_INFO());
            }
        }

        TEST_METHOD(aSmallVolumeBetweenTheStrataKeepsItsLight)
        {
            auto small = cloud(FogShape::Ellipsoid, 1, 0);
            small.halfExtents = Float4(
                static_cast<Float>(0.01), static_cast<Float>(0.01), static_cast<Float>(0.01), Zero<Float>()
            );
            auto thin = mist(1000);
            const Fog fog(std::vector{small, thin});
            const std::vector<Float> albedos{One<Float>(), Zero<Float>()};
            const auto origin = pointOf(-3, -2, 5);
            const auto ray = Ray(origin, normalize3(small.center - origin));
            const FogWay way(fog, ray, static_cast<Float>(20));
            const FogRow row(pointLight(pointOf(3, 3, 0)), fog, way, way.segments(), ray, albedos, way.denseness());
            Assert::IsTrue(row.sum > Zero<Float>(), L"picked", LINE_INFO());
            for (auto stratum = Zero<ASizeT>(); stratum < row.strata; ++stratum)
            {
                Assert::IsTrue(row.weights[stratum] > Zero<Float>(), L"in every stratum", LINE_INFO());
            }
        }

        TEST_METHOD(aSmallDenseFogInAHazeHasStrataOfItsOwn)
        {
            // a small ball in a thin haze: 8 strata of the whole ray would miss the ball
            auto ball = cloud(FogShape::Ellipsoid, 0.5, 0);
            ball.center = pointOf(0, 1, 0);
            ball.halfExtents = zeroW(Float4(static_cast<Float>(0.25)));
            const Fog fog(std::vector{mist(100), ball});
            const auto ray = Ray(pointOf(-10, 1, 0), directionOf(1, 0, 0));
            const FogWay way(fog, ray, static_cast<Float>(40));
            const auto light = pointLight(pointOf(9, 2.5, 0.4));
            const std::vector<Float> albedos{Half<Float>(), Half<Float>()};
            const FogRow row(light, fog, way, way.segments(), ray, albedos, way.denseness());
            Assert::AreEqual(FogRow::MaxStrata, row.strata, L"before it, in it and behind it", LINE_INFO());
            const auto expected = scattered(fog, way, ray, light, 0);
            Assert::AreEqual(expected, static_cast<double>(row.sum), 0.03 * expected, L"together", LINE_INFO());
        }

        TEST_METHOD(noStratumGoesOverAJumpOfTheDensity)
        {
            // a box and an ellipsoid that overlap, a box without a ball beside them and a haze; the lights near, from a
            // spot whose cone cuts the ray, and from far away
            auto ellipsoid = cloud(FogShape::Ellipsoid, 0.7, 0);
            ellipsoid.center = pointOf(-1, 0.5, 0);
            auto form = formCloud(hollowBox(), 0.5);
            form.center = pointOf(0, -1, 0.5);
            FogLight sun;
            sun.distant = true;
            sun.axis = directionOf(0.4, 1, -0.2);
            sun.power = static_cast<Float>(3);
            auto spot = pointLight(pointOf(0.4, 3, 0.3));
            spot.frontOnly = true;
            spot.cone = true;
            spot.opening = spot.center;
            spot.axis = directionOf(-0.1, -1, 0);
            spot.coneRadius = static_cast<Float>(0.1);
            spot.coneSlope = static_cast<Float>(0.4);
            spot.coreSlope = static_cast<Float>(0.3);
            const std::vector<Float> albedos{Half<Float>(), Half<Float>(), Half<Float>(), Half<Float>()};
            auto several = 0;
            for (const auto& fogs :
                 {std::vector{ellipsoid, cloud(FogShape::Box, 0.5, 0), form},
                  std::vector{ellipsoid, cloud(FogShape::Box, 0.5, 0), form, mist(20)}})
            {
                const Fog fog(fogs);
                for (const auto& ray : someRays(200, 2.5))
                {
                    const FogWay way(fog, ray, static_cast<Float>(7));
                    const auto segments = way.segments();
                    for (const auto& light : {pointLight(pointOf(0.4, 1.2, 0.3)), spot, sun})
                    {
                        const FogRow row(light, fog, way, segments, ray, albedos, way.denseness());
                        several += row.strata > FogRow::EvenStrata;
                        for (auto stratum = Zero<ASizeT>(); stratum < row.strata; ++stratum)
                        {
                            FogRow::Lanes lanes;
                            lanes.set(0, row, stratum);
                            const auto begin = x1(lanes.at(Zero<Float8>()).distances);
                            const auto end = x1(lanes.at(One<Float8>()).distances);
                            const auto tolerance = static_cast<Float>(2e-3);
                            auto within = false;
                            for (auto segment = Zero<ASizeT>(); segment < segments.count; ++segment)
                            {
                                within |= begin >= segments.froms[segment] - tolerance
                                    && end <= segments.tos[segment] + tolerance;
                            }
                            Assert::IsTrue(within, L"in one segment", LINE_INFO());
                        }
                    }
                }
            }
            Assert::IsTrue(several > 200, std::to_wstring(several).c_str(), LINE_INFO());
        }

        TEST_METHOD(whereFogsMeetTheSumIsAboutTheScatteredLight)
        {
            auto ellipsoid = cloud(FogShape::Ellipsoid, 0.7, 0);
            ellipsoid.center = pointOf(-0.3, 0.8, 0);
            const Fog fog(std::vector{ellipsoid, cloud(FogShape::Box, 0.5, 0)});
            const std::vector<Float> albedos{Half<Float>(), Half<Float>()};
            const auto light = pointLight(pointOf(0.4, 3, 0.3));
            auto lit = 0;
            for (const auto& ray : someRays(60, 2.5))
            {
                const FogWay way(fog, ray, static_cast<Float>(7));
                if (!way.isFoggy())
                {
                    continue;
                }
                ++lit;
                const FogRow row(light, fog, way, way.segments(), ray, albedos, way.denseness());
                const auto expected = scattered(fog, way, ray, light, 0);
                // (behind the dense fogs little is left of the light, and it varies much within a stratum)
                Assert::AreEqual(
                    expected, static_cast<double>(row.sum), 0.05 * expected + 1e-4, L"the strata's", LINE_INFO()
                );
            }
            Assert::IsTrue(lit > 20, std::to_wstring(lit).c_str(), LINE_INFO());
        }
    };
}
