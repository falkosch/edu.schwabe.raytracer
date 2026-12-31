#pragma once

#include "TreeBracket.h"
#include "TreeDamage.h"
#include "TreeStems.h"

#include <vector>

namespace raytracer
{
    // The bracket fungi on the trunks of a dead tree, by how far it has rotted (TreeDamage::decay) and how many it can
    // have (TreeDamage::fungi): in groups above each other, around a trunk that stands, on the flanks of one that lies
    // (they grow level, as their pores let the spores fall). trunks: what is left of them, where they are now
    [[nodiscard]] std::vector<TreeBracket> growBrackets(const TreeStems& trunks, const TreeDamage& damage);
}
