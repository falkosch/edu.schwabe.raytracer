#pragma once

#include "LeafShape.h"
#include "TreeFacets.h"
#include "TreeSkeleton.h"

#include <vectorization.h>

namespace raytracer
{
    using namespace vectorization;

    // How many facets a stem's tube takes: two per side and segment, one per side at its tip
    [[nodiscard]] constexpr ASizeT facetsPerStem(const UInt_32 segments, const UInt_32 sides, const bool trunk) noexcept
    {
        // (a trunk's goes on below the ground)
        const auto rings = ASizeT{segments} + (trunk ? 1 : 0);
        return (2 * rings - 1) * sides;
    }

    [[nodiscard]] constexpr ASizeT facetsPerLeaf(const LeafShape shape) noexcept
    {
        return shape == LeafShape::Oval ? 4 : shape == LeafShape::Lobed ? 10 : 1;
    }

    // The tree's surface: a tube along each stem, which begins on the middle line of the one that carries it and so
    // leaves no gap, a trunk's below the ground, and the leaves as single sheets. Where a stem broke it ends in
    // splinters. width: a leaf's, as a share of its length
    [[nodiscard]] TreeFacets treeFacets(const TreeSkeleton& skeleton, LeafShape shape, Float width);
}
