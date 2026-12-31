#include "raytracing/shading/sky/clouds/CloudLayer.h"
#include "../../../../stdafx.h"

#include "raytracing/common/float_array.h"
#include "raytracing/shading/sky/air_depth.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <limits>
#include <utility>
#include <vector>

namespace raytracer::sky
{
    namespace
    {
        // The field of a thick kind: how much each noise counts, from the gatherings of clouds over the clouds and
        // their billows to the frills on these, how much is lost up to the top of the layer and from which height on,
        // and how far above the threshold it is as dense as in the middle
        struct ThickField
        {
            Float gatherings, clouds, billows, frills;
            Float loss, lossFrom;
            Float edge;
        };

        constexpr ThickField CumulusField{
            static_cast<Float>(0.5), static_cast<Float>(0.5), static_cast<Float>(0.18), static_cast<Float>(0.07),
            static_cast<Float>(1.1), static_cast<Float>(0.1), static_cast<Float>(0.1)
        };
        constexpr ThickField StratocumulusField{
            static_cast<Float>(0.45), static_cast<Float>(0.5), static_cast<Float>(0.14), static_cast<Float>(0.06),
            static_cast<Float>(0.9), static_cast<Float>(0.45), static_cast<Float>(0.2)
        };

        // The size of the gatherings, the billows and the frills, in clouds
        constexpr auto GatheringSize = static_cast<Float>(3.1);
        constexpr auto BillowSize = static_cast<Float>(0.24);
        constexpr auto FrillSize = static_cast<Float>(0.061);
        // Within how much of the layer a cloud's base begins
        constexpr auto BaseShare = static_cast<Float>(0.06);

        [[nodiscard]] const ThickField& fieldOf(const CloudKind kind) noexcept
        {
            return kind == CloudKind::Cumulus ? CumulusField : StratocumulusField;
        }

        // 0 from 0 down, 1 from 1 up, level at both
        [[nodiscard]] Float8 smoothStep(const Float8& values) noexcept
        {
            const auto t = clamp(values, Zero<Float8>(), One<Float8>());
            return t * t * (Float8(static_cast<Float>(3)) - Two<Float8>() * t);
        }

        // What is left of features of the size to a ray of the width: all to one of a sixth of it, nothing to one as
        // wide as they are
        [[nodiscard]] Float leftOf(const Float size, const Float width) noexcept
        {
            return clamp((size - width) / (static_cast<Float>(0.83) * size), Zero<Float>(), One<Float>());
        }
    }

    CloudLayer::CloudLayer(const CloudLayerParameters& parametersIn, std::shared_ptr<const CloudNoises> noisesIn)
        : parameters(parametersIn), noises(std::move(noisesIn)),
          most((isThin(parametersIn.kind) ? parametersIn.thickness : One<Float>()) / parametersIn.distance),
          threshold(std::numeric_limits<Float>::infinity()), transmittance(One<Float>())
    {
        if (!empty())
        {
            survey();
        }
    }

    const CloudLayerParameters& CloudLayer::getParameters() const noexcept
    {
        return parameters;
    }

    const std::shared_ptr<const CloudNoises>& CloudLayer::getNoises() const noexcept
    {
        return noises;
    }

    bool CloudLayer::shows(const CloudLayerParameters& other) const noexcept
    {
        // the bindings name every member: a new one doesn't compile until it is compared here
        const auto& [kind, seed, cover, height, thickness, size, distance, wind, drift] = parameters;
        return kind == other.kind && seed == other.seed && cover == other.cover && height == other.height
            && thickness == other.thickness && size == other.size && distance == other.distance
            && allTrue(wind == other.wind) && drift == other.drift;
    }

    bool CloudLayer::empty() const noexcept
    {
        return !(parameters.cover > Zero<Float>()) || !(parameters.thickness > Zero<Float>());
    }

    Float3x8 CloudLayer::inClouds(const Float3x8& places) const noexcept
    {
        const auto windX = Float8(x(parameters.wind));
        const auto windZ = Float8(y(parameters.wind));
        const auto perCloud = Float8(One<Float>() / parameters.size);
        return Float3x8(
            (places.soaX * windX + places.soaZ * windZ - Float8(parameters.drift)) * perCloud, places.soaY * perCloud,
            (places.soaZ * windX - places.soaX * windZ) * perCloud
        );
    }

    Float8 CloudLayer::thickField(
        const Float3x8& places, const Float8& heights, const Float width, const Float detailedFrom
    ) const noexcept
    {
        const auto& field = fieldOf(parameters.kind);
        const auto perGathering = Float8(One<Float>() / GatheringSize);
        const auto rolled = parameters.kind == CloudKind::Stratocumulus ? static_cast<Float>(0.6) : One<Float>();
        auto sum = noises->wisps.at(Float3x8(
            places.soaX * perGathering, places.soaY * perGathering * Float8(static_cast<Float>(0.3)),
            places.soaZ * perGathering
        )) * Float8(field.gatherings);
        sum = multiplyAdd(
            noises->billows.at(Float3x8(places.soaX * Float8(rolled), places.soaY, places.soaZ)),
            Float8(field.clouds * leftOf(One<Float>(), width)), sum
        );
        const auto above = max(heights - Float8(field.lossFrom), Zero<Float8>())
            * Float8(One<Float>() / (One<Float>() - field.lossFrom));
        const auto below = One<Float8>() - heights * Float8(One<Float>() / BaseShare);
        sum -= above * Float8(field.loss) + max(below, Zero<Float8>()) * Float8(static_cast<Float>(0.6));
        // (a branch: most places lie in clear air or in the middle of ways between clouds)
        if (!anyTrue(sum > Float8(detailedFrom)))
        {
            return sum;
        }
        const auto addBillows = [&](const Float size, const Float weight)
        {
            // (a branch: most lookups are by rays and steps too wide for the frills)
            if (const auto left = leftOf(size, width); left > Zero<Float>())
            {
                const auto perSize = Float8(One<Float>() / size);
                sum = multiplyAdd(
                    noises->billows.at(Float3x8(places.soaX * perSize, places.soaY * perSize, places.soaZ * perSize)),
                    Float8(weight * left), sum
                );
            }
        };
        addBillows(BillowSize, field.billows);
        addBillows(FrillSize, field.frills);
        return sum;
    }

    Float CloudLayer::leastField() const noexcept
    {
        // (they add their share at most)
        const auto& field = fieldOf(parameters.kind);
        return threshold - field.billows - field.frills;
    }

    Float8 CloudLayer::thinField(const Float3x8& places, const Float width) const noexcept
    {
        const auto at = [&](const Float alongScale, const Float acrossScale, const Float level, const Float8& across)
        {
            return noises->wisps.at(Float3x8(
                places.soaX * Float8(alongScale), Float8(level), across * Float8(acrossScale)
            ));
        };
        if (parameters.kind == CloudKind::Altocumulus)
        {
            const auto puffs = noises->billows.at(Float3x8(
                places.soaX, Float8(static_cast<Float>(1.37)), places.soaZ * Float8(static_cast<Float>(0.8))
            ));
            const auto tufts = noises->billows.at(Float3x8(
                places.soaX * Float8(static_cast<Float>(3.7)), Float8(static_cast<Float>(0.61)),
                places.soaZ * Float8(static_cast<Float>(3.1))
            ));
            return at(static_cast<Float>(0.09), static_cast<Float>(0.14), static_cast<Float>(5.3), places.soaZ)
                * Float8(static_cast<Float>(0.75))
                + puffs * Float8(static_cast<Float>(0.5) * leftOf(One<Float>(), width))
                + tufts * Float8(static_cast<Float>(0.2) * leftOf(static_cast<Float>(0.3), width));
        }
        // streaks that a wind of changing direction bends
        const auto bent = multiplyAdd(
            at(static_cast<Float>(0.45), static_cast<Float>(0.6), static_cast<Float>(2.1), places.soaZ),
            Float8(static_cast<Float>(0.3)), places.soaZ
        );
        const auto patches =
            at(static_cast<Float>(0.6), static_cast<Float>(0.9), static_cast<Float>(6.7), places.soaZ);
        const auto streaks = at(static_cast<Float>(0.9), static_cast<Float>(6), static_cast<Float>(3.4), bent);
        const auto fibres = at(static_cast<Float>(3.1), static_cast<Float>(24), static_cast<Float>(1.2), bent);
        return patches * Float8(static_cast<Float>(0.5))
            + streaks * Float8(static_cast<Float>(0.42) * leftOf(static_cast<Float>(0.16), width))
            + fibres * Float8(static_cast<Float>(0.22) * leftOf(static_cast<Float>(0.04), width));
    }

    Float8 CloudLayer::extinction(const Float3x8& places, const Float width, const bool detailed) const noexcept
    {
        const auto heights = (places.soaY - Float8(parameters.height)) * Float8(One<Float>() / parameters.thickness);
        const auto within = (heights >= Zero<Float8>()) & (heights <= One<Float8>());
        if (!anyTrue(within))
        {
            return Zero<Float8>();
        }
        const auto field = thickField(
            inClouds(places), heights, width / parameters.size,
            detailed ? leastField() : std::numeric_limits<Float>::infinity()
        );
        return select(within, extinctionOf(field, heights), Zero<Float8>());
    }

    Float8 CloudLayer::extinctionOf(const Float8& field, const Float8& heights) const noexcept
    {
        const auto share = clamp(
            (field - Float8(threshold)) * Float8(One<Float>() / fieldOf(parameters.kind).edge), Zero<Float8>(),
            One<Float8>()
        );
        // (a cloud's water grows from its base up)
        const auto water = multiplyAdd(heights, Half<Float8>(), Half<Float8>());
        return share * water * Float8(most);
    }

    bool CloudLayer::mayHold(const Float3x8& places, const Float width) const noexcept
    {
        const auto heights = (places.soaY - Float8(parameters.height)) * Float8(One<Float>() / parameters.thickness);
        const auto within = (heights >= Zero<Float8>()) & (heights <= One<Float8>());
        const auto field = thickField(
            inClouds(places), heights, width / parameters.size, std::numeric_limits<Float>::infinity()
        );
        return anyTrue(within & (field > Float8(leastField())));
    }

    Float8 CloudLayer::depth(const Float3x8& places, const Float width) const noexcept
    {
        return depthOf(thinField(inClouds(places), width / parameters.size));
    }

    Float8 CloudLayer::depthOf(const Float8& field) const noexcept
    {
        const auto edge = parameters.kind == CloudKind::Cirrus ? static_cast<Float>(0.9) : One<Float>();
        const auto share = smoothStep((field - Float8(threshold)) * Float8(One<Float>() / edge));
        return share * Float8(most);
    }

    Float8 CloudLayer::depthTowards(const Float3x8& places, const Float4& direction) const noexcept
    {
        constexpr ASizeT Steps = 48;
        const auto sine = y(direction);
        if (!(sine > Zero<Float>()) || empty())
        {
            return Zero<Float8>();
        }
        const auto level = max(One<Float>() - sine * sine, Zero<Float>());
        // where the ways reach a height above the ground
        const auto distanceTo = [&](const Float height)
        {
            const auto reach = max(Float8(height) - places.soaY, Zero<Float8>());
            const auto root = sqrt(
                Float8(sine * sine) + reach * Float8(Two<Float>() * level / PlanetRadius)
            );
            return Two<Float8>() * reach / (Float8(sine) + root);
        };
        const auto placeAt = [&](const Float8& distances)
        {
            return Float3x8(
                places.soaX + distances * Float8(x(direction)),
                places.soaY + distances * (Float8(sine) + distances * Float8(level / (Two<Float>() * PlanetRadius))),
                places.soaZ + distances * Float8(z(direction))
            );
        };
        if (isThin(parameters.kind))
        {
            const auto middle = parameters.height + Half<Float>() * parameters.thickness;
            const auto slant = Float8(One<Float>() / sineAtHeight(sine, middle));
            return depth(placeAt(distanceTo(middle)), Zero<Float>()) * slant;
        }
        const auto from = distanceTo(parameters.height);
        const auto step = (distanceTo(parameters.height + parameters.thickness) - from)
            * Float8(One<Float>() / static_cast<Float>(Steps));
        auto sum = Zero<Float8>();
        for (auto index = Zero<ASizeT>(); index < Steps; ++index)
        {
            const auto at = from + step * Float8(static_cast<Float>(index) + Half<Float>());
            sum += extinction(placeAt(at), Zero<Float>(), true);
        }
        return sum * step;
    }

    Float CloudLayer::meanTransmittance() const noexcept
    {
        return transmittance;
    }

    void CloudLayer::survey()
    {
        // columns in clouds, whatever the wind has done, spread by the golden ratio over several periods of the largest
        // noise, and the field at some heights in each
        constexpr ASizeT Columns = 512;
        constexpr ASizeT Heights = 24;
        constexpr auto Reach = static_cast<Float>(200);
        constexpr auto StepX = static_cast<Float>(0.7548776662466927);
        constexpr auto StepZ = static_cast<Float>(0.5698402909980532);
        alignas(YMM_ALIGNMENT) constexpr auto Lanes = floatArray({0, 1, 2, 3, 4, 5, 6, 7});
        const auto thin = isThin(parameters.kind);
        constexpr auto everywhere = -std::numeric_limits<Float>::infinity();
        const auto levels = thin ? One<ASizeT>() : Heights;
        const auto heightsOf = [](const ASizeT level)
        {
            return Float8((static_cast<Float>(level) + Half<Float>()) / static_cast<Float>(Heights));
        };
        std::vector<Float8, AlignedAllocator<Float8, YMM_ALIGNMENT>> fields(Columns * levels);
        std::vector<Float> highest;
        highest.reserve(Columns * Float8::SIZE);
        for (auto column = Zero<ASizeT>(); column < Columns; ++column)
        {
            const auto numbers = Float8(static_cast<Float>(column * Float8::SIZE)) + Float8(Lanes.data());
            const auto alongX = numbers * Float8(StepX);
            const auto alongZ = numbers * Float8(StepZ);
            auto places = Float3x8(
                (alongX - floor(alongX)) * Float8(Reach), Zero<Float8>(), (alongZ - floor(alongZ)) * Float8(Reach)
            );
            auto most8 = Float8(-std::numeric_limits<Float>::max());
            for (auto level = Zero<ASizeT>(); level < levels; ++level)
            {
                const auto heights = heightsOf(level);
                places.soaY = (Float8(parameters.height) + heights * Float8(parameters.thickness))
                    * Float8(One<Float>() / parameters.size);
                const auto field = thin ? thinField(places, Zero<Float>())
                                        : thickField(places, heights, Zero<Float>(), everywhere);
                fields[column * levels + level] = field;
                most8 = max(most8, field);
            }
            for (auto lane = Zero<ASizeT>(); lane < Float8::SIZE; ++lane)
            {
                highest.push_back(most8[lane]);
            }
        }
        std::ranges::sort(highest, std::greater());
        const auto covered = static_cast<ASizeT>(
            clamp(parameters.cover, Zero<Float>(), One<Float>()) * static_cast<Float>(highest.size() - One<ASizeT>())
        );
        threshold = highest[covered];

        const auto perLevel = Float8(parameters.thickness / static_cast<Float>(Heights));
        auto passed = Zero<Float8>();
        for (auto column = Zero<ASizeT>(); column < Columns; ++column)
        {
            auto depths = Zero<Float8>();
            for (auto level = Zero<ASizeT>(); level < levels; ++level)
            {
                const auto& field = fields[column * levels + level];
                depths += thin ? depthOf(field) : extinctionOf(field, heightsOf(level)) * perLevel;
            }
            passed += exp(-depths);
        }
        transmittance = horizontalSum(passed) / static_cast<Float>(Columns * Float8::SIZE);
    }
}
