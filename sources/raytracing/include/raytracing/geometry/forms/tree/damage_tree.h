#pragma once

#include "TreeDamage.h"
#include "TreeSkeleton.h"

namespace raytracer
{
    // What is left of a grown tree: the parts that have rotted or broken off are gone, the others stay where they
    // grew, or lie where they fell, on the ground through the origin. Which parts go first comes from the seed of
    // the damage: a further decayed tree has none that a fresher one had lost
    [[nodiscard]] TreeSkeleton damageTree(const TreeSkeleton& grown, const TreeDamage& damage);
}
