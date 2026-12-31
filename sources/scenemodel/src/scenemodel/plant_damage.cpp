#include "scenemodel/plant_damage.h"
#include "../stdafx.h"

#include "scenemodel/falling_trees.h"
#include "scenemodel/plants_compilation.h"
#include "scenemodel/WoodShelter.h"
#include "scenemodel/random_share.h"
#include "scenemodel/tree_damage.h"

#include <raytracing/geometry/forms/landscape/find_fall.h>
#include <shading/sampling.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <numeric>

namespace scenemodel
{
    using raytracer::TreeDamage;
    using raytracer::TreeFall;

    namespace
    {
        enum Use : UInt_32
        {
            DeadUse = 0x20u,
            YearsUse = 0x21u,
            BreakUse = 0x22u,
        };

        // The steps of the damages: every state that looks its own way once
        constexpr std::array DecaySteps{0.0, 0.012, 0.06, 0.2, 0.4, 0.58, 0.67, 0.85};
        constexpr std::array TornSteps{0.0, 0.15, 0.35, 0.6, 1.0};
        constexpr auto SlopeStep = static_cast<Float>(10);

        // A dead tree that has rotted further has no twigs left that shelter others
        constexpr auto BareDecay = static_cast<Float>(0.06);

        // How the plants shelter each other: the trees do, not bushes, ferns and grass
        [[nodiscard]] WoodShelter shelterOf(
            const std::span<const PlantsModel> kinds, const std::span<const raytracer::PlantPlace> places,
            const Float2& size, const Float from
        )
        {
            std::vector<WoodShelter::Tree> trees;
            trees.reserve(places.size());
            for (const auto& plant : places)
            {
                const auto& form = kinds[plant.kind].plant.form;
                const auto shelters = form.kind == FormKind::Tree && form.tree.stems == 1;
                trees.push_back({
                    Float2(x(plant.position), z(plant.position)),
                    shelters ? form.tree.height * plant.size : Zero<Float>()
                });
            }
            return {trees, size, from};
        }

        template <ASizeT Count>
        [[nodiscard]] Float nearest(const std::array<double, Count>& steps, const Float value) noexcept
        {
            auto best = static_cast<Float>(steps[0]);
            for (const auto step : steps)
            {
                const auto each = static_cast<Float>(step);
                best = std::abs(each - value) < std::abs(best - value) ? each : best;
            }
            return best;
        }

        // The seed of what is left to chance for a plant, by where it stands: another density leaves the others' alone
        [[nodiscard]] UInt_32 seedAt(const UInt_32 seed, const Float4& foot) noexcept
        {
            constexpr auto PerUnit = static_cast<Float>(1024);
            const auto along = [](const Float value)
            {
                return static_cast<UInt_32>(static_cast<Int_32>(std::floor(value * PerUnit)));
            };
            return shading::deriveSeed(shading::deriveSeed(seed, along(x(foot))), along(z(foot)));
        }
    }

    raytracer::PlantGrid standingTrunks(
        const std::span<const PlantsModel> kinds, const Float2& size,
        const std::span<const raytracer::PlantPlace> places, const std::span<const Float2> others
    )
    {
        raytracer::PlantGrid standing(size, places.size() + others.size());
        for (const auto& plant : places)
        {
            const auto& form = kinds[plant.kind].plant.form;
            if (form.kind == FormKind::Tree && form.tree.stems == 1)
            {
                standing.add(x(plant.position), z(plant.position));
            }
        }
        for (const auto& foot : others)
        {
            standing.add(x(foot), y(foot));
        }
        return standing;
    }

    std::vector<PlantFate> damagePlants(
        const std::span<const PlantsModel> kinds, const StormModel& storm, const raytracer::Mesh& ground,
        const raytracer::LandscapeParameters& landscape, const std::span<const Float> crownRadii,
        raytracer::PlantGrid& standing, const std::span<raytracer::PlantPlace> places
    )
    {
        std::vector<PlantFate> fates(places.size());
        // the storm meets the trees one after the other: what it fells leaves a gap for those behind
        const auto stormy = storm.speed > Zero<Float>();
        auto shelter = shelterOf(
            kinds, stormy ? std::span<const raytracer::PlantPlace>(places) : std::span<const raytracer::PlantPlace>{},
            landscape.size, storm.direction
        );
        auto order = shelter.upwindFirst();
        if (!stormy)
        {
            order.resize(places.size());
            std::iota(order.begin(), order.end(), Zero<ASizeT>());
        }
        for (const auto index : order)
        {
            auto& plant = places[index];
            const auto& kind = kinds[plant.kind];
            if (kind.plant.form.kind != FormKind::Tree)
            {
                continue;
            }
            auto tree = kind.plant.form.tree;
            const auto seed = seedAt(static_cast<UInt_32>(kind.seed), plant.position);
            // bushes, ferns and grass bend
            tree.condition.storm = tree.stems == 1 ? storm : StormModel{};
            tree.condition.drought = variantDrought(
                tree.condition.drought, static_cast<int>(plant.variant),
                std::clamp(kind.variants, 1, PlantsModel::MaxVariants)
            );
            if (randomShare(seed, DeadUse) < kind.dead)
            {
                // as many die each year: any of the years until they are gone is as likely
                tree.condition.yearsDead = max(
                    tree.condition.yearsDead, tree.condition.yearsToRot * randomShare(seed, YearsUse)
                );
            }
            auto chances = TreeChances::of(seed);
            if (stormy)
            {
                chances.wind *= shelter.windAt(index);
            }
            auto damage = treeDamage(tree, chances);
            damage.decay = nearest(DecaySteps, damage.decay);
            damage.tornBranches = nearest(TornSteps, damage.tornBranches);
            if (damage.fall != TreeFall::Standing)
            {
                const auto length = tree.height * plant.size;
                const auto distance = TrunkDistance * tree.trunkRadius * plant.size;
                const auto fall = raytracer::findFall(
                    ground, landscape.size, landscape.clearings, standing, plant.position, length,
                    crownRadii[plant.kind] * plant.size, distance, damage.direction, FallSpread
                );
                if (fall)
                {
                    // it falls towards its own +x
                    plant.turn = -fall->direction;
                    plant.pitch = fall->slope;
                    // (what else broke in its fall shows more)
                    damage.tornBranches = Zero<Float>();
                    if (damage.fall == TreeFall::Snapped)
                    {
                        // all of a variant break at one height
                        damage.breakHeight = breakHeight(
                            shading::deriveSeed(static_cast<UInt_32>(kind.seed) + plant.variant, BreakUse)
                        );
                        // the stump stays about upright
                        damage.groundSlope = SlopeStep * std::round(fall->slope / SlopeStep);
                        plant.pitch = fall->slope - damage.groundSlope;
                    }
                    else
                    {
                        fates[index].pit = groundPit(
                            damage, tree.condition, Float2(x(plant.position), z(plant.position)), plant.size,
                            fall->direction
                        );
                    }
                    standing.addLine(plant.position, fall->direction, length, distance);
                }
                else
                {
                    // the others hold it, or it would have fallen into the clearing
                    damage = heldUp(damage, tree.condition);
                    damage.decay = nearest(DecaySteps, damage.decay);
                }
            }
            if (stormy && (damage.fall != TreeFall::Standing || damage.decay > BareDecay))
            {
                shelter.remove(index);
            }
            if (damage.fall != TreeFall::Snapped)
            {
                // (no other mesh for what doesn't show)
                damage.breakHeight = TreeDamage{}.breakHeight;
            }
            damage.direction = Zero<Float>();
            fates[index].damage = damage;
            fates[index].moss = mossAfter(tree.condition, yearsDead(tree.condition, damage));
        }
        return fates;
    }
}
