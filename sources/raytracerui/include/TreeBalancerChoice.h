#pragma once

namespace raytracerui
{
    // A KD-tree balancer as the Config panel picks it: its kind (an index into treeBalancerNames()) and the threshold
    // of the fixed-iterations SAH balancer (kind 0)
    struct TreeBalancerChoice
    {
        int kind{6};
        int threshold{25};

        [[nodiscard]] bool operator==(const TreeBalancerChoice&) const = default;
    };
}
