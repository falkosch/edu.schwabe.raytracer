#include "raytracing_tests.h"

#include <raytracing/shading/sky/clouds/CloudMap.h>
#include <raytracing/shading/sky/clouds/Clouds.h>
#include <raytracing/shading/sky/sky_direction.h>

#include <array>
#include <cmath>
#include <memory>
#include <numbers>
#include <vector>

namespace raytracer::test
{
    using sky::CloudKind;
    using BandBlocks = sky::HosekWilkieSky::BandBlocks;

    namespace
    {
        constexpr std::array Kinds{
            CloudKind::Cirrus, CloudKind::Altocumulus, CloudKind::Stratocumulus, CloudKind::Cumulus,
            CloudKind::Cumulonimbus
        };

        [[nodiscard]] const std::shared_ptr<const sky::CloudNoises>& noises()
        {
            static const auto Noises = std::make_shared<const sky::CloudNoises>(One<UInt_32>());
            return Noises;
        }

        [[nodiscard]] std::shared_ptr<const sky::CloudLayer>
        layerOf(const CloudKind kind, const Float cover, const Float height = static_cast<Float>(1200))
        {
            sky::CloudLayerParameters parameters;
            parameters.kind = kind;
            parameters.cover = cover;
            parameters.height = height;
            parameters.distance = isThin(kind) ? static_cast<Float>(300) : static_cast<Float>(25);
            return std::make_shared<const sky::CloudLayer>(parameters, noises());
        }

        [[nodiscard]] BandBlocks even(const Float value)
        {
            return {Float8(value), Float8(value)};
        }

        // Air that hardly takes any light, a sky and a ground of the radiances
        [[nodiscard]] sky::CloudSurroundings surroundings(const Float ofSky, const Float ofGround)
        {
            sky::CloudSurroundings surroundings;
            surroundings.sky = even(ofSky);
            surroundings.ground = even(ofGround);
            const auto thin = Float8(static_cast<Float>(1e-3));
            surroundings.air = {sky::AirDepth{thin, thin}, sky::AirDepth{thin, thin}};
            return surroundings;
        }

        [[nodiscard]] sky::CloudLight sunAt(const double degrees)
        {
            return sky::CloudLight{
                sky::skyDirection(static_cast<Float>(degrees * std::numbers::pi / 180.0), Zero<Float>()),
                static_cast<Float>(0.0045), even(One<Float>())
            };
        }

        // Directions above the horizon, evenly spread
        template <typename Function>
        void overSky(const int count, const Function& function)
        {
            for (auto index = 0; index < count; ++index)
            {
                const auto up = (static_cast<Float>(index) + Half<Float>()) / static_cast<Float>(count);
                const auto level = std::sqrt(One<Float>() - up * up);
                const auto turn = static_cast<Float>(2.399963) * static_cast<Float>(index);
                function(Float4(level * std::cos(turn), up, level * std::sin(turn), Zero<Float>()));
            }
        }
    }

    TEST_CLASS(CloudsTest)
    {
    public:
        // A thermal camera sees half as much of a cloud's depth, and the cloud at its height
        TEST_METHOD(hideHalfTheirDepthOfHeat)
        {
            for (const auto kind : Kinds)
            {
                const auto layer = layerOf(kind, static_cast<Float>(0.6));
                const auto& parameters = layer->getParameters();
                const sky::Clouds clouds({layer}, surroundings(One<Float>(), One<Float>()));
                auto hidden = Zero<Float>();
                overSky(300, [&](const Float4& direction)
                {
                    const auto cover = clouds.cover(direction, Zero<Float>());
                    const auto passed = clouds.view(direction, Zero<Float>()).transmittance;
                    // (where next to nothing passes the marches end)
                    Assert::AreEqual(
                        vectorization::sqrt(passed), One<Float>() - cover.share, static_cast<Float>(0.07), L"share",
                        LINE_INFO()
                    );
                    if (cover.share > static_cast<Float>(0.01))
                    {
                        Assert::IsTrue(
                            cover.height >= parameters.height
                                && cover.height <= parameters.height + parameters.thickness,
                            L"height", LINE_INFO()
                        );
                    }
                    hidden += cover.share;
                });
                Assert::IsTrue(hidden > static_cast<Float>(50), L"clouds there", LINE_INFO());
                Assert::AreEqual(Zero<Float>(), clouds.cover(-OneY<Float4>(), Zero<Float>()).share, L"below",
                                 LINE_INFO());
            }
        }

        TEST_METHOD(letAsMuchLightThroughAsTheirShadesOnAverage)
        {
            for (const auto kind : Kinds)
            {
                const auto layer = layerOf(kind, Half<Float>());
                const sky::Clouds clouds({layer}, surroundings(One<Float>(), One<Float>()));
                Assert::AreEqual(layer->meanTransmittance(), clouds.meanPassed(OneY<Float4>()),
                                 static_cast<Float>(0.12), L"from above", LINE_INFO());
                Assert::IsTrue(clouds.meanPassed(sunAt(15.0).direction)
                                   < clouds.meanPassed(OneY<Float4>()) + static_cast<Float>(0.05),
                               L"less from the side", LINE_INFO());
            }
        }

        // Clouds take no light: with the same light from everywhere they can't be seen. (The sky's light arises in its
        // air, so air that is deep enough to be as bright everywhere; that above a cloud is a little less deep)
        TEST_METHOD(vanishInEvenLight)
        {
            for (const auto kind : Kinds)
            {
                auto around = surroundings(One<Float>(), One<Float>());
                const auto deep = Float8(static_cast<Float>(6));
                around.air = {sky::AirDepth{deep, Zero<Float8>()}, sky::AirDepth{deep, Zero<Float8>()}};
                const sky::Clouds clouds({layerOf(kind, static_cast<Float>(0.7))}, around);
                auto hidden = Zero<Float>();
                overSky(400, [&](const Float4& direction)
                {
                    const auto view = clouds.view(direction, static_cast<Float>(0.002));
                    const auto seen = view.light[0] + view.ofSky[0];
                    hidden += One<Float>() - view.transmittance;
                    Assert::IsTrue(
                        allTrue(abs(seen - One<Float8>()) < Float8(static_cast<Float>(0.06))), L"as bright as the sky",
                        LINE_INFO()
                    );
                });
                Assert::IsTrue(hidden > static_cast<Float>(80), L"clouds there", LINE_INFO());
            }
        }

        // Clouds send a part of the sun's light down and none of it twice: over many places what they scatter and what
        // passes them is less than what arrives
        TEST_METHOD(scatterTheSunsLightWithoutAdding)
        {
            for (const auto kind : Kinds)
            {
                for (const auto elevation : {20.0, 50.0})
                {
                    constexpr auto Places = 16;
                    constexpr auto Count = 300;
                    const auto sun = sunAt(elevation);
                    auto scattered = Zero<Float>();
                    auto passed = Zero<Float>();
                    for (auto place = 0; place < Places; ++place)
                    {
                        auto parameters = layerOf(kind, static_cast<Float>(0.6))->getParameters();
                        parameters.drift = static_cast<Float>(place) * static_cast<Float>(8547);
                        auto around = surroundings(Zero<Float>(), Zero<Float>());
                        around.lights.push_back(sun);
                        const sky::Clouds clouds(
                            {std::make_shared<const sky::CloudLayer>(parameters, noises())}, around
                        );
                        overSky(Count, [&](const Float4& direction)
                        {
                            const auto view = clouds.view(direction, static_cast<Float>(0.02));
                            const Float light = view.light[0][0];
                            Assert::IsTrue(light >= Zero<Float>() && std::isfinite(light), L"a radiance", LINE_INFO());
                            scattered += light * y(direction);
                            const auto there = direction * Float4(static_cast<Float>(40000));
                            passed += x1(clouds.passes(Float3x8(Float8(x(there)), Zero<Float8>(), Float8(z(there))),
                                                       sun.direction));
                        });
                    }
                    constexpr auto Rays = static_cast<Float>(Places * Count);
                    const auto down = scattered * Two<Float>() * Pi<Float>() / Rays / y(sun.direction);
                    const auto straight = passed / Rays;
                    Assert::IsTrue(down > static_cast<Float>(0.05), L"light comes down", LINE_INFO());
                    Assert::IsTrue(down + straight < static_cast<Float>(0.98), L"less than arrives", LINE_INFO());
                }
            }
        }

        // As much passes them from above as from below, and through the parts of a way that something splits as along
        // the whole of it, also where it splits inside a cloud
        TEST_METHOD(hideAsMuchFromAboveAndFromInside)
        {
            for (const auto kind : Kinds)
            {
                const sky::Clouds clouds(
                    {layerOf(kind, static_cast<Float>(0.6))}, surroundings(One<Float>(), One<Float>())
                );
                const auto& parameters = clouds.getLayers().front()->getParameters();
                const auto passed = [&clouds](const sky::AirPath& path)
                {
                    return clouds.view(path, Zero<Float>()).transmittance;
                };
                auto difference = Zero<Float>();
                auto splitDifference = Zero<Float>();
                auto hidden = Zero<Float>();
                constexpr auto Count = 200;
                for (auto index = 0; index < Count; ++index)
                {
                    const auto place = Float4(
                        static_cast<Float>(index * 97), Zero<Float>(), static_cast<Float>(index * 53), Zero<Float>()
                    );
                    const auto above = place + OneY<Float4>() * Float4(static_cast<Float>(6000));
                    const auto fromBelow = passed(sky::AirPath(OneY<Float4>(), place));
                    difference += vectorization::abs(fromBelow - passed(sky::AirPath(-OneY<Float4>(), above)));
                    hidden += One<Float>() - fromBelow;

                    const auto half = parameters.height + static_cast<Float>(0.4) * parameters.thickness;
                    const auto within = place + OneY<Float4>() * Float4(half);
                    splitDifference += vectorization::abs(
                        fromBelow - passed(sky::AirPath(OneY<Float4>(), place, half))
                        * passed(sky::AirPath(OneY<Float4>(), within))
                    );
                }
                Assert::IsTrue(hidden > static_cast<Float>(5), L"clouds there", LINE_INFO());
                Assert::IsTrue(difference < static_cast<Float>(0.05 * Count), L"from above", LINE_INFO());
                Assert::IsTrue(splitDifference < static_cast<Float>(0.05 * Count), L"in two parts", LINE_INFO());

                // none above them, all of them from below
                const auto top = parameters.height + parameters.thickness;
                const auto over = OneY<Float4>() * Float4(top + One<Float>());
                Assert::AreEqual(One<Float>(), passed(sky::AirPath(OneY<Float4>(), over)), L"over them", LINE_INFO());
                Assert::AreEqual(Zero<Float>(), clouds.shareAbove(top), L"none above", LINE_INFO());
                Assert::AreEqual(One<Float>(), clouds.shareAbove(clouds.lowest()), L"all above", LINE_INFO());
            }
        }

        // From above they can hardly be seen in even light either: with the air before them and the ground below, less
        // bright by the air alone that is missing above them
        TEST_METHOD(vanishInEvenLightFromAbove)
        {
            for (const auto kind : Kinds)
            {
                auto around = surroundings(One<Float>(), One<Float>());
                const auto depth = Float8(static_cast<Float>(0.3));
                around.air = {sky::AirDepth{depth, Zero<Float8>()}, sky::AirDepth{depth, Zero<Float8>()}};
                const sky::Clouds clouds({layerOf(kind, static_cast<Float>(0.7))}, around);
                const auto& parameters = clouds.getLayers().front()->getParameters();
                const auto least =
                    std::exp(-(parameters.height + parameters.thickness) / sky::AirDepth::MoleculesHeight);
                overSky(200, [&](const Float4& direction)
                {
                    const auto path = sky::AirPath(
                        direction * Float4(One<Float>(), NegativeOne<Float>(), One<Float>(), One<Float>()),
                        OneY<Float4>() * Float4(static_cast<Float>(7000))
                    );
                    // (past the ground the air goes on)
                    if (!(path.length() < sky::AirPath::Never))
                    {
                        return;
                    }
                    const auto view = clouds.view(path, static_cast<Float>(0.002));
                    const auto ofGround = exp(-around.air[0].along(path, path.length())) * Float8(view.transmittance);
                    // (the whole air's light along the level is 1 but for what passes it)
                    const auto seen = view.light[0] + view.ofSky[0] + ofGround;
                    Assert::IsTrue(
                        allTrue(
                            (seen > Float8(least - static_cast<Float>(0.03)))
                                & (seen < Float8(static_cast<Float>(1.02)))
                        ), L"as bright as the ground", LINE_INFO()
                    );
                });
            }
        }

        // After sunset the sun lights the high clouds from below, the low ones no more, and later none
        TEST_METHOD(glowAfterSunsetTheHigherTheLonger)
        {
            const auto lightAt = [](const double elevation, const Float height)
            {
                auto around = surroundings(Zero<Float>(), Zero<Float>());
                around.lights.push_back(sunAt(elevation));
                const sky::Clouds clouds({layerOf(CloudKind::Cirrus, static_cast<Float>(0.9), height)}, around);
                auto sum = Zero<Float>();
                overSky(200, [&](const Float4& direction)
                {
                    sum += clouds.view(direction, static_cast<Float>(0.01)).light[0][0];
                });
                return sum;
            };
            const auto high = static_cast<Float>(9000);
            const auto low = static_cast<Float>(500);
            Assert::IsTrue(lightAt(-2.0, high) > Zero<Float>(), L"high ones", LINE_INFO());
            Assert::AreEqual(Zero<Float>(), lightAt(-5.0, low), L"low ones", LINE_INFO());
            Assert::AreEqual(Zero<Float>(), lightAt(-20.0, high), L"at night", LINE_INFO());
        }

        // The map gives on average what the rays see, and its sums are those over all directions
        TEST_METHOD(theMapHoldsWhatTheRaysSee)
        {
            auto around = surroundings(One<Float>(), Half<Float>());
            around.lights.push_back(sunAt(35.0));
            const sky::Clouds clouds(
                {layerOf(CloudKind::Cumulus, static_cast<Float>(0.4)),
                 layerOf(CloudKind::Cirrus, static_cast<Float>(0.5), static_cast<Float>(8000))}, around
            );
            // (a sky that is brighter towards one side)
            const auto clearSky = [](const Float4& direction)
            {
                return even(One<Float>() + Half<Float>() * x(direction));
            };
            const sky::CloudMap map(clouds, clearSky);
            constexpr auto Count = 20000;
            auto seen = Zero<Float>();
            auto held = Zero<Float>();
            auto facingUp = Zero<Float>();
            auto passed = Zero<Float>();
            auto passedOfMap = Zero<Float>();
            overSky(Count, [&](const Float4& direction)
            {
                const auto view = clouds.view(direction, static_cast<Float>(0.005));
                const Float radiance = view.light[0][3] + view.ofSky[0][3] * clearSky(direction)[0][3];
                const auto ofMap = map.at(direction);
                seen += radiance;
                facingUp += radiance * y(direction);
                held += ofMap.bands[0][3];
                passed += view.transmittance;
                passedOfMap += ofMap.transmittance;
                Assert::IsTrue(ofMap.ofClouds >= Zero<Float>() && ofMap.ofClouds <= static_cast<Float>(1.0001),
                               L"the clouds' share", LINE_INFO());
            });
            const auto perDirection = Two<Float>() * Pi<Float>() / static_cast<Float>(Count);
            Assert::AreEqual(seen, held, static_cast<Float>(0.01) * seen, L"the radiance", LINE_INFO());
            // (its rays are wider, and so are the clouds' edges to them)
            Assert::AreEqual(passed, passedOfMap, static_cast<Float>(0.05) * passed, L"what passes", LINE_INFO());
            Assert::AreEqual(
                seen * perDirection, static_cast<Float>(map.sum()[0][3]),
                static_cast<Float>(0.01) * seen * perDirection, L"the sum", LINE_INFO()
            );
            Assert::AreEqual(
                facingUp * perDirection, static_cast<Float>(map.irradiance()[0][3]),
                static_cast<Float>(0.01) * facingUp * perDirection, L"the irradiance", LINE_INFO()
            );
        }

        // Layers in any order, the lowest first; those without clouds don't count
        TEST_METHOD(sortsItsLayers)
        {
            const auto low = layerOf(CloudKind::Cumulus, static_cast<Float>(0.4));
            const auto high = layerOf(CloudKind::Cirrus, static_cast<Float>(0.5), static_cast<Float>(8000));
            const auto none = layerOf(CloudKind::Cumulus, Zero<Float>());
            const sky::Clouds clouds({high, none, low}, surroundings(One<Float>(), One<Float>()));
            Assert::IsTrue(clouds.getLayers() == std::vector{low, high}, L"sorted", LINE_INFO());
            Assert::AreEqual(
                low->meanTransmittance() * high->meanTransmittance(), clouds.meanTransmittance(),
                static_cast<Float>(1e-6), L"through both", LINE_INFO()
            );
            Assert::IsTrue(sky::Clouds({none}, surroundings(One<Float>(), One<Float>())).empty(), L"none", LINE_INFO());
        }
    };
}
