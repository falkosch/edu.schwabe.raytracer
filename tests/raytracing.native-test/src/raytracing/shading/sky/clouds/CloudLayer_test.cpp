#include "raytracing_tests.h"

#include <raytracing/shading/sky/clouds/CloudLayer.h>

#include <array>
#include <bit>
#include <cmath>
#include <memory>

namespace raytracer::test
{
    using sky::CloudKind;
    using sky::CloudLayer;
    using sky::CloudLayerParameters;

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

        [[nodiscard]] CloudLayer layerOf(const CloudKind kind, const Float cover)
        {
            CloudLayerParameters parameters;
            parameters.kind = kind;
            parameters.cover = cover;
            return CloudLayer(parameters, noises());
        }

        // 8 places on the ground of the index-th block, all blocks' spread evenly over 600 km
        [[nodiscard]] Float3x8 groundOf(const int index)
        {
            const auto placed = [index](const double step)
            {
                alignas(YMM_ALIGNMENT) std::array<Float, 8> places{};
                for (auto lane = 0; lane < 8; ++lane)
                {
                    const auto turns = (77777 + index * 8 + lane) * step;
                    places[lane] = static_cast<Float>((turns - std::floor(turns) - 0.5) * 6e5);
                }
                return Float8(places.data());
            };
            return Float3x8(placed(0.7548776662466927), Zero<Float8>(), placed(0.5698402909980532));
        }

        // 8 places in a row, a few steps apart, from the index-th on
        [[nodiscard]] Float3x8 placesFrom(const int index, const Float step, const Float height)
        {
            const auto along = Float8(
                Zero<Float>(), One<Float>(), Two<Float>(), static_cast<Float>(3), static_cast<Float>(4),
                static_cast<Float>(5), static_cast<Float>(6), static_cast<Float>(7)
            );
            // (rows a long way from each other, at no even distance)
            const auto row = static_cast<Float>(index);
            return Float3x8(
                along * Float8(step) + Float8(row * static_cast<Float>(1713)), Float8(height),
                along * Float8(step * static_cast<Float>(0.7)) + Float8(row * static_cast<Float>(2911))
            );
        }
    }

    TEST_CLASS(CloudLayerTest)
    {
    public:
        // As much of the sky seen from below holds clouds as the layer is asked to have
        TEST_METHOD(coversTheShareThatItIsAskedTo)
        {
            constexpr auto Rows = 1500;
            for (const auto kind : Kinds)
            {
                for (const auto cover : {static_cast<Float>(0.15), static_cast<Float>(0.5), static_cast<Float>(0.85)})
                {
                    const auto layer = layerOf(kind, cover);
                    auto covered = Zero<Float>();
                    for (auto row = 0; row < Rows; ++row)
                    {
                        const auto depths = layer.depthTowards(groundOf(row), OneY<Float4>());
                        covered += horizontalSum(select(depths > Zero<Float8>(), One<Float8>(), Zero<Float8>()));
                    }
                    covered /= static_cast<Float>(Rows * 8);
                    Assert::AreEqual(cover, covered, static_cast<Float>(0.03), L"covered", LINE_INFO());
                }
                Assert::IsTrue(layerOf(kind, Zero<Float>()).empty(), L"none", LINE_INFO());
                Assert::IsFalse(layerOf(kind, static_cast<Float>(0.1)).empty(), L"some", LINE_INFO());
            }
        }

        // The mean transmittance is that of light from straight above over many places
        TEST_METHOD(knowsWhatItLetsThroughOnAverage)
        {
            constexpr auto Rows = 1500;
            for (const auto kind : Kinds)
            {
                const auto layer = layerOf(kind, Half<Float>());
                auto passed = Zero<Float>();
                for (auto row = 0; row < Rows; ++row)
                {
                    passed += horizontalSum(exp(-layer.depthTowards(groundOf(row), OneY<Float4>())));
                }
                Assert::AreEqual(
                    passed / static_cast<Float>(Rows * 8), layer.meanTransmittance(), static_cast<Float>(0.03),
                    L"passed", LINE_INFO()
                );
            }
        }

        // Where the cheap look finds no clouds there are none, and beyond the layer's base and top neither
        TEST_METHOD(looksAheadWithoutMissingClouds)
        {
            for (const auto kind : {CloudKind::Stratocumulus, CloudKind::Cumulus, CloudKind::Cumulonimbus})
            {
                const auto layer = layerOf(kind, static_cast<Float>(0.3));
                const auto& parameters = layer.getParameters();
                auto held = 0;
                for (auto row = 0; row < 4000; ++row)
                {
                    const auto share = static_cast<Float>(row % 21) / static_cast<Float>(20);
                    const auto places = placesFrom(
                        row, static_cast<Float>(37), parameters.height + share * parameters.thickness
                    );
                    const auto dense = anyTrue(layer.extinction(places, Zero<Float>(), true) > Zero<Float8>());
                    held += dense ? 1 : 0;
                    Assert::IsTrue(!dense || layer.mayHold(places, Zero<Float>()), L"seen ahead", LINE_INFO());
                }
                Assert::IsTrue(held > 100 && held < 3900, L"clouds and gaps", LINE_INFO());
                for (const auto height :
                     {parameters.height - One<Float>(), parameters.height + parameters.thickness + One<Float>()})
                {
                    Assert::IsFalse(
                        anyTrue(
                            layer.extinction(placesFrom(1, static_cast<Float>(400), height), Zero<Float>(), true)
                                > Zero<Float8>()
                        ), L"beside the layer", LINE_INFO()
                    );
                }
            }
        }

        // Rain falls from its clouds alone, down to the ground or to where the air has taken it up, and shades it
        TEST_METHOD(rainsUnderItsClouds)
        {
            for (const auto kind : Kinds)
            {
                auto parameters = layerOf(kind, Half<Float>()).getParameters();
                const auto dry = CloudLayer(parameters, noises());
                Assert::AreEqual(dry.base(), dry.bottom(), L"nothing below them", LINE_INFO());
                parameters.rain = static_cast<Float>(0.1);
                const auto layer = CloudLayer(parameters, noises());
                Assert::IsFalse(dry.shows(parameters), L"another layer", LINE_INFO());
                const auto reach = layer.base() - layer.bottom();
                Assert::IsTrue(reach > Zero<Float>() && layer.bottom() >= Zero<Float>(), L"below them", LINE_INFO());

                auto rains = 0;
                auto underClouds = 0;
                constexpr auto Rows = 500;
                for (auto row = 0; row < Rows; ++row)
                {
                    // (without wind it falls straight)
                    auto places = groundOf(row);
                    const auto clouds = dry.depthTowards(places, OneY<Float4>());
                    const auto both = layer.depthTowards(places, OneY<Float4>());
                    Assert::IsTrue(allTrue(both >= clouds * Float8(static_cast<Float>(0.999))), L"more", LINE_INFO());
                    places.soaY = Float8(layer.base() - static_cast<Float>(0.4) * reach);
                    const auto falling = layer.fallingAt(places, Zero<Float>()) > Zero<Float8>();
                    Assert::IsTrue(
                        allTrue(falling == (layer.extinction(places, Zero<Float>(), true) > Zero<Float8>())),
                        L"nothing else there", LINE_INFO()
                    );
                    const auto count = [](const auto& mask)
                    {
                        return std::popcount(static_cast<unsigned>(isNegative(mask)));
                    };
                    rains += count(falling);
                    underClouds += count(falling & (clouds > Zero<Float8>()));
                    places.soaY = Float8(max(layer.bottom() - static_cast<Float>(20), Zero<Float>()));
                    if (layer.bottom() > static_cast<Float>(20))
                    {
                        Assert::IsFalse(
                            anyTrue(layer.extinction(places, Zero<Float>(), true) > Zero<Float8>()), L"dry air",
                            LINE_INFO()
                        );
                    }
                }
                Assert::IsTrue(rains > Rows / 10 && rains < Rows * 6, L"under some", LINE_INFO());
                Assert::IsTrue(underClouds > rains * 9 / 10, L"from clouds", LINE_INFO());
            }
        }

        // Another seed other clouds, the same parameters the same; the wind carries them along
        TEST_METHOD(theSeedTheWindAndTheParametersMakeTheClouds)
        {
            CloudLayerParameters parameters;
            parameters.wind = Float2(static_cast<Float>(0.6), static_cast<Float>(-0.8));
            const CloudLayer layer(parameters, noises());
            Assert::IsTrue(layer.shows(parameters), L"its own", LINE_INFO());
            const auto depthsAt = [](const CloudLayer& of, const Float x, const Float z)
            {
                return of.depthTowards(
                    placesFrom(3, static_cast<Float>(700), Zero<Float>())
                        + Float3x8(Float8(x), Zero<Float8>(), Float8(z)), OneY<Float4>()
                );
            };
            const auto before = depthsAt(layer, Zero<Float>(), Zero<Float>());
            const auto again = depthsAt(CloudLayer(parameters, noises()), Zero<Float>(), Zero<Float>());
            Assert::IsTrue(allTrue(before == again), L"the same", LINE_INFO());

            parameters.drift = static_cast<Float>(1000);
            const CloudLayer later(parameters, noises());
            Assert::IsFalse(layer.shows(parameters), L"carried on", LINE_INFO());
            const auto after = depthsAt(later, static_cast<Float>(600), static_cast<Float>(-800));
            Assert::IsTrue(
                allTrue(abs(before - after) <= max(before, Float8(One<Float>())) * Float8(static_cast<Float>(0.01))),
                L"1000 m along the wind", LINE_INFO()
            );

            parameters.drift = Zero<Float>();
            parameters.seed = Two<UInt_32>();
            const CloudLayer other(parameters, std::make_shared<const sky::CloudNoises>(Two<UInt_32>()));
            Assert::IsFalse(allTrue(before == depthsAt(other, Zero<Float>(), Zero<Float>())), L"others", LINE_INFO());
        }

        // The depth on the way to a light is the extinction summed up along it
        TEST_METHOD(theDepthTowardsALightIsTheSumOnTheWay)
        {
            const auto layer = layerOf(CloudKind::Cumulus, static_cast<Float>(0.6));
            const auto& parameters = layer.getParameters();
            const auto direction = normalize3(Float4(One<Float>(), Two<Float>(), Half<Float>(), Zero<Float>()));
            auto seen = Zero<Float>();
            auto apart = Zero<Float>();
            for (auto row = 0; row < 40; ++row)
            {
                const auto places = placesFrom(row, static_cast<Float>(333), Zero<Float>());
                constexpr auto Steps = 2000;
                const auto step =
                    (parameters.height + parameters.thickness) / y(direction) / static_cast<Float>(Steps);
                auto sum = Zero<Float8>();
                for (auto index = 0; index < Steps; ++index)
                {
                    const auto distance = (static_cast<Float>(index) + Half<Float>()) * step;
                    sum += layer.extinction(
                        places + Float3x8(convert<Float3>(direction * Float4(distance))), Zero<Float>(), true
                    );
                }
                sum *= Float8(step);
                const auto depths = layer.depthTowards(places, direction);
                // (what counts is the light that passes; single ways may meet a wisp between two steps)
                const auto differences = abs(exp(-sum) - exp(-depths));
                Assert::IsTrue(allTrue(differences < Float8(static_cast<Float>(0.3))), L"each", LINE_INFO());
                apart += horizontalSum(differences);
                seen += horizontalSum(depths);
            }
            Assert::IsTrue(apart / static_cast<Float>(40 * 8) < static_cast<Float>(0.015), L"all", LINE_INFO());
            Assert::IsTrue(seen > One<Float>(), L"clouds on the way", LINE_INFO());
        }
    };
}
