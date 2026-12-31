#pragma once

#include "CriticalWinds.h"
#include "TreeChances.h"
#include "TreeModel.h"

#include <raytracing/geometry/forms/landscape/GroundPit.h>
#include <raytracing/geometry/forms/tree/TreeDamage.h>

namespace scenemodel
{
    // The share of its wood's density that a tree of the condition has lost after as many years: a smooth step over the
    // years that it takes to rot (Peytavie et al. 2024)
    [[nodiscard]] Float decayAfter(const TreeConditionModel& condition, Float years) noexcept;

    // The winds that fell a tree that has rotted that far (Peytavie et al. 2024 after Seidl et al. 2014 and Hale et
    // al. 2015): they turn it by 111.7 d^2 h v^2 Nm (d: its diameter at the height of the chest), its roots hold by its
    // stem's weight, its trunk by its wood's strength
    [[nodiscard]] CriticalWinds criticalWinds(const TreeModel& tree, Float decay = Float{}) noexcept;

    // Where the storm breaks the trunk of a tree of the seed, as a share of its height
    [[nodiscard]] Float breakHeight(UInt_32 seed) noexcept;

    // What the tree's condition made of it: the parts that it lost since it died, and what the storm did
    [[nodiscard]] raytracer::TreeDamage treeDamage(const TreeModel& tree, const TreeChances& chances) noexcept;

    // What the storm did to a tree that others held as it fell: it lost branches only
    [[nodiscard]] raytracer::TreeDamage
    heldUp(raytracer::TreeDamage damage, const TreeConditionModel& condition) noexcept;

    // How far the tree's crown reaches around its trunk, without what it bends
    [[nodiscard]] Float crownReach(const TreeModel& tree) noexcept;

    // For how many years the wood of a tree with the damage has been dead: since its death or the storm that felled it
    [[nodiscard]] Float yearsDead(const TreeConditionModel& condition, const raytracer::TreeDamage& damage) noexcept;

    // The share of dead wood that moss has covered after as many years
    [[nodiscard]] Float mossAfter(const TreeConditionModel& condition, Float years) noexcept;

    // The pit that an uprooted tree of the size (a factor of its own lengths) left where it stood: the direction is its
    // fall's, from +x towards +z
    [[nodiscard]] raytracer::GroundPit groundPit(
        const raytracer::TreeDamage& damage, const TreeConditionModel& condition, const Float2& foot, Float size,
        Float direction
    ) noexcept;
}
