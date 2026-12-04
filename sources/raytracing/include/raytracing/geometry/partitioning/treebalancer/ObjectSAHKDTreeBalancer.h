#pragma once

#include "../KDTreeBalancer.h"

namespace raytracer
{
    using namespace vectorization;
    using namespace primitives;

    // Splits the geometry, not space: a bounding volume hierarchy in the KD-tree's layout. Each geometry node lies
    // whole in one leaf, so the tree can follow deforming geometry (KDTreeRoot::refit()). Of the splits of the geometry
    // sorted by its boxes' centers on each axis, it takes the one that costs the least by the surface area heuristic
    // (Wald, Boulos and Shirley 2007, "Ray Tracing Deformable Scenes Using Dynamic Bounding Volume Hierarchies").
    class ObjectSAHKDTreeBalancer : public KDTreeBalancer
    {
        [[nodiscard]] bool split(
            const KDTreeBuildParameters& parameters, Subtree subtree, Subtree& childA, Subtree& childB
        ) const override;

    public:
        ~ObjectSAHKDTreeBalancer() override;
    };
}
