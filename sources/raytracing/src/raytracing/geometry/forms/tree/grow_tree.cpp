#include "raytracing/geometry/forms/tree/grow_tree.h"
#include "../../../../stdafx.h"

#include "raytracing/geometry/forms/tree/Joint.h"
#include "raytracing/geometry/forms/tree/Sprouts.h"
#include "raytracing/geometry/forms/tree/crown_length.h"
#include "raytracing/geometry/forms/tree/lane_directions.h"
#include "raytracing/common/lane_random.h"
#include "raytracing/geometry/forms/tree/tree_facets.h"

#include <shading/sampling.h>

namespace raytracer
{
    namespace
    {
        // The uses of a part's random numbers
        constexpr UInt_32 TurnUse = 0x1u;
        constexpr UInt_32 AngleUse = 0x2u;
        constexpr UInt_32 LengthUse = 0x3u;
        // Of a stem, where the first of what grows on it stands around it
        constexpr UInt_32 FirstTurnUse = 0x5u;

        constexpr auto Lanes = Float8::SIZE;
        constexpr auto PerDegree = static_cast<Float>(3.14159265358979323846 / 180.0);
        constexpr auto FullTurn = static_cast<Float>(2.0 * 3.14159265358979323846);

        // The golden angle: no two of many stand above each other. The leaves' and the trunks'
        constexpr auto GoldenTurn = static_cast<Float>(137.50776405);

        // How far apart the trunks stand, in their radii at the ground
        constexpr auto TrunkDistance = static_cast<Float>(1.5);

        // The rings of the trunks are closer at the ground, where they flare
        constexpr auto TrunkSpacing = static_cast<Float>(1.4);

        // How much shorter branches on branches get towards the tip (Weber and Penn 1995)
        constexpr auto TipShortening = static_cast<Float>(0.6);

        // The shortest and thinnest branch, as a share of the longest and of the trunk
        constexpr auto Least = static_cast<Float>(0.02);
        constexpr auto Thinnest = static_cast<Float>(1e-4);

        // How much of a stem's radius a branch's takes at most
        constexpr auto Widest = static_cast<Float>(0.95);

        [[nodiscard]] UInt_32 detailOf(const TreeParameters& parameters, const ASizeT level) noexcept
        {
            constexpr ASizeT Bits = 32;
            return level < Bits ? min(parameters.detail, TreeParameters::MaxDetail) >> level : Zero<UInt_32>();
        }

        [[nodiscard]] UInt_32 segmentsOf(const TreeParameters& parameters, const ASizeT level) noexcept
        {
            return max(detailOf(parameters, level), Two<UInt_32>());
        }

        [[nodiscard]] UInt_32 sidesOf(const TreeParameters& parameters, const ASizeT level) noexcept
        {
            return max(detailOf(parameters, level), 3u);
        }

        // The ways that 8 sprouts take from their joints: out by an angle (in degrees), around by the arrangement
        [[nodiscard]] Float3x8 waysFrom(
            const Joint& joint, const Int8& stems, const std::vector<UInt_32>& stemSeeds, const UInt8_32& seeds,
            const BranchArrangement arrangement, const UInt_32 perWhorl, const Float turn, const Float8& angle,
            const Float variation
        ) noexcept
        {
            Float8 around;
            if (arrangement == BranchArrangement::Around)
            {
                const auto first = laneRandom(
                    UInt8_32(
                        stemSeeds[static_cast<ASizeT>(stems[0])], stemSeeds[static_cast<ASizeT>(stems[1])],
                        stemSeeds[static_cast<ASizeT>(stems[2])], stemSeeds[static_cast<ASizeT>(stems[3])],
                        stemSeeds[static_cast<ASizeT>(stems[4])], stemSeeds[static_cast<ASizeT>(stems[5])],
                        stemSeeds[static_cast<ASizeT>(stems[6])], stemSeeds[static_cast<ASizeT>(stems[7])]
                    ), FirstTurnUse
                );
                // in turns, whose whole ones don't count
                around = fract(
                    first + joint.node * Float8(turn / static_cast<Float>(360))
                    + joint.inWhorl / Float8(static_cast<Float>(max(perWhorl, One<UInt_32>())))
                ) * Float8(FullTurn);
            }
            else
            {
                // left and right by turns, from the upper side
                const auto number = joint.node * Float8(static_cast<Float>(perWhorl)) + joint.inWhorl;
                const auto odd = number - Two<Float8>() * floor(Half<Float8>() * number);
                around = Float8(static_cast<Float>(0.25) * FullTurn) * (One<Float8>() - Two<Float8>() * odd);
            }
            around += Float8(variation * PerDegree) * laneVariation(seeds, TurnUse);
            const auto out = (angle + Float8(variation) * laneVariation(seeds, AngleUse)) * Float8(PerDegree);
            Float8 aroundSines;
            Float8 aroundCosines;
            sincos(around, aroundSines, aroundCosines);
            Float8 outSines;
            Float8 outCosines;
            sincos(out, outSines, outCosines);
            const auto side = joint.upper * aroundCosines + cross(joint.along, joint.upper) * aroundSines;
            return normalize(joint.along * outCosines + side * outSines);
        }

        // The upper side of what goes a way: up across it, or, where it goes straight up or down, on the side of what
        // carries it
        [[nodiscard]] Float3x8 upperOf(const Float3x8& way, const Joint& joint) noexcept
        {
            const auto up = Float3x8(Zero<Float8>(), One<Float8>(), Zero<Float8>());
            return across(up, way, across(joint.along, way, across(joint.upper, way, joint.upper)));
        }

        [[nodiscard]] TreeStems growTrunks(
            const TreeParameters& parameters, const ASizeT mostFacets, bool& limited, TreeCarriers& carriers
        )
        {
            const auto segments = segmentsOf(parameters, Zero<ASizeT>());
            const auto sides = sidesOf(parameters, Zero<ASizeT>());
            const auto most = max(mostFacets / facetsPerStem(segments, sides, true), One<ASizeT>());
            const auto trunks = min(static_cast<ASizeT>(max(parameters.stems, One<UInt_32>())), most);
            const auto bare = parameters.levels.empty() ? Zero<Float>() : parameters.levels.front().bare;
            StemHabit habit;
            habit.bend = parameters.bend;
            habit.wobble = parameters.wobble * PerDegree;
            habit.flare = parameters.flare;
            habit.firstFork = bare;
            habit.forkAngle = Half<Float>() * parameters.forkAngle * PerDegree;
            auto count = trunks;
            while (habit.forks < parameters.forks && Two<ASizeT>() * count <= most)
            {
                count *= Two<ASizeT>();
                ++habit.forks;
            }
            habit.forkDistance = Half<Float>() * (One<Float>() - bare)
                / static_cast<Float>(max(parameters.forks, One<UInt_32>()));
            limited = limited || trunks < parameters.stems || habit.forks < parameters.forks;

            TreeStems stems(count, segments, sides, TrunkSpacing);
            const auto lanes = Float8(Float4(0, 1, 2, 3), Float4(4, 5, 6, 7));
            const auto up = Float3x8(Zero<Float8>(), One<Float8>(), Zero<Float8>());
            for (auto first = Zero<ASizeT>(); first < stems.getStride(); first += Lanes)
            {
                StemStart start;
                start.seeds = shading::deriveSeeds(shading::deriveSeed(~parameters.seed, Zero<UInt_32>()),
                                                   static_cast<UInt_32>(first));
                const auto number = Float8(static_cast<Float>(first)) + lanes;
                Float8 sines;
                Float8 cosines;
                sincos(
                    fract(number * Float8(GoldenTurn / static_cast<Float>(360)) + laneRandom(
                        UInt8_32(parameters.seed), TurnUse
                    )) * Float8(FullTurn), sines, cosines
                );
                const auto side = Float3x8(cosines, Zero<Float8>(), sines);
                start.point = side * (sqrt(number)
                    * Float8(TrunkDistance * parameters.trunkRadius * (One<Float>() + parameters.flare)));
                Float8 leanSines;
                Float8 leanCosines;
                sincos(
                    (Float8(parameters.lean) + Float8(parameters.leanVariation) * laneVariation(start.seeds, AngleUse))
                    * Float8(PerDegree), leanSines, leanCosines
                );
                start.along = up * leanCosines + side * leanSines;
                start.upper = across(up, start.along, side);
                // the first one is as high as the tree
                start.vigor = max(
                    One<Float8>() - select(
                        number > Zero<Float8>(), Float8(parameters.stemVariation) * laneRandom(start.seeds, LengthUse),
                        Zero<Float8>()
                    ), Float8(Least)
                );
                start.length = Float8(parameters.height) * start.vigor;
                start.radius = Float8(parameters.trunkRadius) * start.vigor;
                stems.begin(first, start);
            }
            const auto growTo = [&stems, &habit](const ASizeT from, const ASizeT to)
            {
                for (auto first = from / Lanes * Lanes; first < to; first += Lanes)
                {
                    stems.grow(first, habit);
                }
            };
            growTo(Zero<ASizeT>(), trunks);
            carriers.resize(stems.getStride());
            auto grown = trunks;
            for (auto fork = Zero<UInt_32>(); fork < habit.forks; ++fork)
            {
                for (auto stem = Zero<ASizeT>(); stem < grown; ++stem)
                {
                    stems.beginFork(grown + stem, stem, fork, habit);
                    carriers.stems[grown + stem] = static_cast<Int>(stem);
                    carriers.places[grown + stem] = stems.getStarts()[grown + stem];
                }
                // (those of the first block that had grown grow the same again)
                growTo(grown, Two<ASizeT>() * grown);
                grown *= Two<ASizeT>();
            }
            return stems;
        }

        [[nodiscard]] TreeStems growBranches(
            const TreeParameters& parameters, const ASizeT level, const TreeStems& on, const Sprouts& sprouts,
            TreeCarriers& carriers
        )
        {
            const auto& branches = parameters.levels[level];
            TreeStems stems(
                sprouts.getCount(), segmentsOf(parameters, level + One<ASizeT>()),
                sidesOf(parameters, level + One<ASizeT>())
            );
            StemHabit habit;
            habit.bend = branches.bend;
            habit.wobble = branches.wobble * PerDegree;
            // the circle within the stem's facets
            const auto within = Float8(
                Widest * vectorization::cos(Pi<Float>() / static_cast<Float>(on.getSides()))
            );
            carriers.resize(stems.getStride());
            const auto blocks = static_cast<int>(stems.getStride() / Lanes);
#pragma omp parallel for if (blocks > 16)
            for (auto block = 0; block < blocks; ++block)
            {
                const auto first = static_cast<ASizeT>(block) * Lanes;
                StemStart start;
                start.seeds = sprouts.seedsAt(first);
                const Joint joint(on, sprouts, first, branches.perWhorl, branches.bare);
                store(sprouts.stemsAt(first), carriers.stems.data() + first);
                store(joint.place, carriers.places.data() + first);
                start.point = joint.point;
                start.along = waysFrom(
                    joint, sprouts.stemsAt(first), on.getSeeds(), start.seeds, branches.arrangement, branches.perWhorl,
                    branches.turn, mix(Float8(branches.tipAngle), Float8(branches.angle), joint.fromTip),
                    branches.angleVariation
                );
                start.upper = upperOf(start.along, joint);
                const auto shape = level == Zero<ASizeT>()
                                       ? crownLength(parameters.crown, joint.fromTip)
                                       : One<Float8>() - Float8(TipShortening) * joint.place;
                start.vigor = max(
                    shape * (One<Float8>() + Float8(branches.lengthVariation) * laneVariation(start.seeds, LengthUse)),
                    Float8(Least)
                );
                const auto share = Float8(branches.length) * start.vigor;
                start.length = joint.stemLength * share;
                start.radius = max(
                    min(joint.stemRadius * pow(share, Float8(parameters.thinning)), joint.radius * within),
                    Float8(Thinnest * parameters.trunkRadius)
                );
                stems.begin(first, start);
                stems.grow(first, habit);
            }
            return stems;
        }

        void growLeaves(
            const TreeParameters& parameters, const TreeStems& on, const Sprouts& sprouts, TreeSkeleton& skeleton
        )
        {
            const auto& leaves = parameters.leaves;
            const auto places = (sprouts.getCount() + Lanes - One<ASizeT>()) / Lanes * Lanes;
            skeleton.leafCount = sprouts.getCount();
            skeleton.leafPoints.resize(places);
            skeleton.leafDirections.resize(places);
            skeleton.leafNormals.resize(places);
            skeleton.leafSizes.resize(places);
            skeleton.leafCarriers.resize(places);
            const auto blocks = static_cast<int>(places / Lanes);
#pragma omp parallel for if (blocks > 16)
            for (auto block = 0; block < blocks; ++block)
            {
                const auto first = static_cast<ASizeT>(block) * Lanes;
                const auto seeds = sprouts.seedsAt(first);
                const Joint joint(on, sprouts, first, One<UInt_32>(), leaves.bare);
                store(sprouts.stemsAt(first), skeleton.leafCarriers.stems.data() + first);
                store(joint.place, skeleton.leafCarriers.places.data() + first);
                auto way = waysFrom(
                    joint, sprouts.stemsAt(first), on.getSeeds(), seeds, leaves.arrangement, One<UInt_32>(), GoldenTurn,
                    Float8(leaves.angle), leaves.angleVariation
                );
                // the side towards the branch's tip is a leaf's upper one, but where it lies in the plane of the
                // branch's leaves
                const auto grown = leaves.arrangement == BranchArrangement::Flat
                                       ? across(joint.upper, way, across(joint.along, way, joint.upper))
                                       : across(joint.along, way, across(joint.upper, way, joint.upper));
                auto normal = grown;
                if (leaves.bend != Zero<Float>())
                {
                    way = bent(way, leaves.bend);
                    normal = across(grown, way, across(joint.along, way, joint.upper));
                }
                if (leaves.facing > Zero<Float>())
                {
                    const auto facing = Float8(leaves.facing);
                    normal = across(
                        mix(normal, upperOf(way, joint), facing), way, normal
                    );
                }
                skeleton.leafPoints.set(first, joint.point);
                skeleton.leafDirections.set(first, way);
                skeleton.leafNormals.set(first, normal);
                store(
                    Float8(leaves.size) * max(
                        One<Float8>() + Float8(leaves.sizeVariation) * laneVariation(seeds, LengthUse), Float8(Least)
                    ), skeleton.leafSizes.data() + first
                );
            }
        }
    }

    TreeSkeleton growTree(const TreeParameters& parameters, const ASizeT mostFacets)
    {
        TreeSkeleton skeleton;
        skeleton.levels.push_back(
            growTrunks(parameters, mostFacets, skeleton.limited, skeleton.carriers.emplace_back())
        );
        const auto& trunks = skeleton.levels.front();
        const auto trunkFacets = trunks.getCount() * facetsPerStem(trunks.getSegments(), trunks.getSides(), true);
        auto left = mostFacets - min(trunkFacets, mostFacets);
        for (auto level = Zero<ASizeT>(); level < parameters.levels.size(); ++level)
        {
            const auto& branches = parameters.levels[level];
            const auto& on = skeleton.levels.back();
            const auto perStem = facetsPerStem(
                segmentsOf(parameters, level + One<ASizeT>()), sidesOf(parameters, level + One<ASizeT>()), false
            );
            const Sprouts sprouts(
                on, branches.length > Zero<Float>() ? branches.count : Zero<UInt_32>(), branches.bare, left / perStem
            );
            skeleton.limited = skeleton.limited || sprouts.isLimited();
            auto grown = growBranches(parameters, level, on, sprouts, skeleton.carriers.emplace_back());
            left -= grown.getCount() * perStem;
            skeleton.levels.push_back(std::move(grown));
        }
        const auto& leaves = parameters.leaves;
        const Sprouts sprouts(
            skeleton.levels.back(), leaves.count, leaves.bare, left / facetsPerLeaf(leaves.shape), leaves.share
        );
        skeleton.limited = skeleton.limited || sprouts.isLimited();
        growLeaves(parameters, skeleton.levels.back(), sprouts, skeleton);
        return skeleton;
    }
}
