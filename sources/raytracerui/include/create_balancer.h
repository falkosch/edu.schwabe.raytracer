#pragma once

#include "TreeBalancerChoice.h"

#include <raytracing.h>

#include <memory>
#include <span>

namespace raytracerui
{
    // The names of the KD-tree balancers by TreeBalancerChoice::kind
    [[nodiscard]] std::span<const char* const> treeBalancerNames() noexcept;

    // The balancer of the choice; nullptr for an unknown kind
    [[nodiscard]] std::unique_ptr<const raytracer::KDTreeBalancer> createBalancer(const TreeBalancerChoice& choice);
}
