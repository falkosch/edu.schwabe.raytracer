#pragma once

#include "FallMotions.h"
#include "TreeDamage.h"
#include "TreeSkeleton.h"

namespace raytracer
{
    // The share of its earth that the plate of a tree still holds that has rotted that far (TreeDamage::decay)
    [[nodiscard]] Float earthHeld(Float decay) noexcept;

    // Gives an uprooted tree what came out of the ground with it, as it fell (the motion 1): its roots, spread flat
    // around the trunk, a few of them down, and the earth that they hold, which falls off as they rot
    void addRootPlate(
        const TreeStems& trunks, const TreeDamage& damage, const FallMotions& motions, TreeSkeleton& tree
    );
}
