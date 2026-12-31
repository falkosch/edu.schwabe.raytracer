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
        // (its height has a profile of its own: anvilProfile)
        constexpr ThickField CumulonimbusField{
            static_cast<Float>(0.55), static_cast<Float>(0.5), static_cast<Float>(0.16), static_cast<Float>(0.06),
            static_cast<Float>(0), static_cast<Float>(0), static_cast<Float>(0.1)
        };

        // The size of the gatherings, the billows and the frills, in clouds
        constexpr auto GatheringSize = static_cast<Float>(3.1);
        constexpr auto BillowSize = static_cast<Float>(0.24);
        constexpr auto FrillSize = static_cast<Float>(0.061);
        // Within how much of the layer a cloud's base begins
        constexpr auto BaseShare = static_cast<Float>(0.06);

        [[nodiscard]] const ThickField& fieldOf(const CloudKind kind) noexcept
        {
            return kind == CloudKind::Cumulus ? CumulusField
                : kind == CloudKind::Cumulonimbus ? CumulonimbusField
                : StratocumulusField;
        }

        // What falls from clouds of the kind at the height: from about 2500 m on they lie in the frost
        [[nodiscard]] Precipitation::Kind fallingFrom(const CloudKind kind, const Float height) noexcept
        {
            constexpr auto Frost = static_cast<Float>(2500);
            return kind == CloudKind::Cirrus ? Precipitation::Kind::Crystals
                : height > Frost ? Precipitation::Kind::Snow
                : Precipitation::Kind::Rain;
        }

        // 0 from 0 down, 1 from 1 up, level at both
        [[nodiscard]] Float8 smoothStep(const Float8& values) noexcept
        {
            const auto t = clamp(values, Zero<Float8>(), One<Float8>());
            return t * t * (Float8(static_cast<Float>(3)) - Two<Float8>() * t);
        }

        // How much a height within a thunderstorm's cloud belongs to its anvil, and what the field loses there: its
        // tower narrows, the anvil spreads far beyond it, and the stratosphere ends it
        [[nodiscard]] Float8 anvilShare(const Float8& heights) noexcept
        {
            return smoothStep((heights - Float8(static_cast<Float>(0.66))) * Float8(static_cast<Float>(6)));
        }

        [[nodiscard]] Float8 anvilProfile(const Float8& heights, const Float8& anvil) noexcept
        {
            const auto narrowing = smoothStep((heights - Float8(static_cast<Float>(0.05))) * Two<Float8>());
            const auto end = smoothStep((heights - Float8(static_cast<Float>(0.93))) * Float8(static_cast<Float>(15)));
            return narrowing * Float8(static_cast<Float>(0.12)) - anvil * Float8(static_cast<Float>(0.3))
                + end * Float8(static_cast<Float>(1.5));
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
          threshold(std::numeric_limits<Float>::infinity()), transmittance(One<Float>()),
          falling(fallingFrom(parametersIn.kind, base()), parametersIn.rain, base(), parametersIn.windSpeed)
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
        const auto& [kind, seed, cover, height, thickness, size, distance, wind, drift, rain, windSpeed] = parameters;
        return kind == other.kind && seed == other.seed && cover == other.cover && height == other.height
            && thickness == other.thickness && size == other.size && distance == other.distance
            && allTrue(wind == other.wind) && drift == other.drift && rain == other.rain
            && windSpeed == other.windSpeed;
    }

    bool CloudLayer::empty() const noexcept
    {
        return !(parameters.cover > Zero<Float>()) || !(parameters.thickness > Zero<Float>());
    }

    Float CloudLayer::base() const noexcept
    {
        return parameters.height + (isThin(parameters.kind) ? Half<Float>() * parameters.thickness : Zero<Float>());
    }

    Float CloudLayer::bottom() const noexcept
    {
        return empty() ? base() : base() - falling.reach();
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
        const Float3x8& placesIn, const Float8& heights, const Float width, const Float detailedFrom
    ) const noexcept
    {
        const auto& field = fieldOf(parameters.kind);
        const auto storms = parameters.kind == CloudKind::Cumulonimbus;
        const auto anvil = storms ? anvilShare(heights) : Zero<Float8>();
        // (the wind up there carries the anvils ahead)
        const auto places = storms ? Float3x8(
            placesIn.soaX - anvil * Float8(static_cast<Float>(0.15)), placesIn.soaY, placesIn.soaZ
        ) : placesIn;
        // (a storm's towers stand upright, from their base up into the anvils)
        const auto upright = storms ? places.soaY * Float8(static_cast<Float>(0.3)) : places.soaY;
        const auto perGathering = Float8(One<Float>() / GatheringSize);
        const auto rolled = parameters.kind == CloudKind::Stratocumulus ? static_cast<Float>(0.6) : One<Float>();
        auto sum = noises->wisps.at(Float3x8(
            places.soaX * perGathering, upright * perGathering * Float8(static_cast<Float>(0.3)),
            places.soaZ * perGathering
        )) * Float8(field.gatherings);
        sum = multiplyAdd(
            noises->billows.at(Float3x8(places.soaX * Float8(rolled), upright, places.soaZ)),
            Float8(field.clouds * leftOf(One<Float>(), width)), sum
        );
        const auto above = max(heights - Float8(field.lossFrom), Zero<Float8>())
            * Float8(One<Float>() / (One<Float>() - field.lossFrom));
        const auto below = One<Float8>() - heights * Float8(One<Float>() / BaseShare);
        sum -= above * Float8(field.loss) + max(below, Zero<Float8>()) * Float8(static_cast<Float>(0.6));
        if (storms)
        {
            sum -= anvilProfile(heights, anvil);
        }
        // (a branch: most places lie in clear air or in the middle of ways between clouds)
        if (!anyTrue(sum > Float8(detailedFrom)))
        {
            return sum;
        }
        // (ice has no billows)
        const auto smoother = One<Float8>() - anvil * Float8(static_cast<Float>(0.7));
        const auto addBillows = [&](const Float size, const Float weight)
        {
            // (a branch: most lookups are by rays and steps too wide for the frills)
            if (const auto left = leftOf(size, width); left > Zero<Float>())
            {
                const auto perSize = Float8(One<Float>() / size);
                sum = multiplyAdd(
                    noises->billows.at(Float3x8(places.soaX * perSize, places.soaY * perSize, places.soaZ * perSize)),
                    Float8(weight * left) * smoother, sum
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
        // (a branch: of a thin layer nothing else counts here)
        const auto falls = fallingAt(places, width);
        if (isThin(parameters.kind))
        {
            return falls;
        }
        const auto heights = (places.soaY - Float8(parameters.height)) * Float8(One<Float>() / parameters.thickness);
        const auto within = (heights >= Zero<Float8>()) & (heights <= One<Float8>());
        if (!anyTrue(within))
        {
            return falls;
        }
        const auto field = thickField(
            inClouds(places), heights, width / parameters.size,
            detailed ? leastField() : std::numeric_limits<Float>::infinity()
        );
        return select(within, extinctionOf(field, heights), falls);
    }

    Float8 CloudLayer::fallingAt(const Float3x8& places, const Float width) const noexcept
    {
        // from how high in a thick layer it comes, and the size of its strands, in clouds
        constexpr auto Source = static_cast<Float>(0.3);
        constexpr auto StrandSize = static_cast<Float>(0.07);
        // (first: most layers let nothing fall)
        if (!(falling.reach() > Zero<Float>()))
        {
            return Zero<Float8>();
        }
        const auto below = Float8(base()) - places.soaY;
        // (what lies at one of its ends lies in it, however that was rounded)
        const auto tolerance = static_cast<Float>(1e-3) * base();
        const auto within = (below > Float8(-tolerance)) & (below < Float8(falling.reach() + tolerance));
        const auto depths = max(below, Zero<Float8>());
        if (!anyTrue(within))
        {
            return Zero<Float8>();
        }
        // where it left the clouds that have gone ahead since
        const auto ahead = falling.behind(depths);
        const auto thin = isThin(parameters.kind);
        auto from = inClouds(Float3x8(
            places.soaX + ahead * Float8(x(parameters.wind)),
            Float8(parameters.height + Source * parameters.thickness),
            places.soaZ + ahead * Float8(y(parameters.wind))
        ));
        const auto widthInClouds = width / parameters.size;
        constexpr auto All = std::numeric_limits<Float>::infinity();
        const auto field =
            thin ? thinField(from, widthInClouds) : thickField(from, Float8(Source), widthInClouds, All);
        // from the middles of the clouds, not from their edges
        const auto share = smoothStep(
            (field - Float8(threshold + (thin ? static_cast<Float>(0.2) : Zero<Float>())))
            * Float8(static_cast<Float>(thin ? 4 : 8))
        );
        if (!anyTrue(within & (share > Zero<Float8>())))
        {
            return Zero<Float8>();
        }
        constexpr auto PerStrand = 1 / StrandSize;
        const auto strands = noises->wisps.at(Float3x8(
            from.soaX * Float8(PerStrand), Float8(static_cast<Float>(4.7)), from.soaZ * Float8(PerStrand)
        )) * Float8(leftOf(StrandSize, widthInClouds));
        const auto stranded = max(One<Float8>() + strands * Float8(static_cast<Float>(1.5)), Zero<Float8>());
        return select(within, share * stranded * falling.left(depths) * Float8(falling.most()), Zero<Float8>());
    }

    Float8 CloudLayer::extinctionOf(const Float8& field, const Float8& heights) const noexcept
    {
        const auto share = clamp(
            (field - Float8(threshold)) * Float8(One<Float>() / fieldOf(parameters.kind).edge), Zero<Float8>(),
            One<Float8>()
        );
        // (a cloud's water grows from its base up)
        const auto water = multiplyAdd(heights, Half<Float8>(), Half<Float8>());
        if (parameters.kind == CloudKind::Cumulonimbus)
        {
            // (the ice of the anvils is thinner)
            return share * water * (One<Float8>() - anvilShare(heights) * Float8(static_cast<Float>(0.75)))
                * Float8(most);
        }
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
        const auto depthBetween = [&](const Float low, const Float high, const ASizeT steps)
        {
            const auto from = distanceTo(low);
            const auto step = (distanceTo(high) - from) * Float8(One<Float>() / static_cast<Float>(steps));
            auto sum = Zero<Float8>();
            for (auto index = Zero<ASizeT>(); index < steps; ++index)
            {
                const auto at = from + step * Float8(static_cast<Float>(index) + Half<Float>());
                sum += extinction(placeAt(at), Zero<Float>(), true);
            }
            return sum * step;
        };
        // (what falls has no fine shapes along its way)
        constexpr ASizeT FallingSteps = 12;
        const auto ofFalling =
            falling.reach() > Zero<Float>() ? depthBetween(bottom(), base(), FallingSteps) : Zero<Float8>();
        if (isThin(parameters.kind))
        {
            const auto middle = base();
            const auto slant = Float8(One<Float>() / sineAtHeight(sine, middle));
            // (places above it have none)
            return ofFalling + select(
                places.soaY < Float8(middle), depth(placeAt(distanceTo(middle)), Zero<Float>()) * slant, Zero<Float8>()
            );
        }
        return ofFalling + depthBetween(parameters.height, parameters.height + parameters.thickness, Steps);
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
