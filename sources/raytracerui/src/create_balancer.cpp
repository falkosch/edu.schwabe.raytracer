#include "create_balancer.h"
#include "stdafx.h"

#include <raytracing/geometry/partitioning/treebalancer/ArithmeticMeanKDTreeBalancer.h>
#include <raytracing/geometry/partitioning/treebalancer/BruteForceSAHKDTreeBalancer.h>
#include <raytracing/geometry/partitioning/treebalancer/FixedIterationsSAHKDTreeBalancer.h>
#include <raytracing/geometry/partitioning/treebalancer/MaxAxisKDTreeBalancer.h>
#include <raytracing/geometry/partitioning/treebalancer/MedianKDTreeBalancer.h>
#include <raytracing/geometry/partitioning/treebalancer/ObjectSAHKDTreeBalancer.h>
#include <raytracing/geometry/partitioning/treebalancer/RotatingAxisKDTreeBalancer.h>

#include <array>

namespace raytracerui
{
    namespace
    {
        constexpr std::array<const char*, 7> Names{
            "Fixed Iterations SAH", "Brute Force SAH", "Median", "Arithmetic Mean", "Max Axis", "Rotating Axis",
            "Object SAH"
        };
    }

    std::span<const char* const> treeBalancerNames() noexcept
    {
        return Names;
    }

    std::unique_ptr<const KDTreeBalancer> createBalancer(const TreeBalancerChoice& choice)
    {
        switch (choice.kind)
        {
        case 0: return std::make_unique<FixedIterationsSAHKDTreeBalancer>(static_cast<ASizeT>(choice.threshold));
        case 1: return std::make_unique<BruteForceSAHKDTreeBalancer>();
        case 2: return std::make_unique<MedianKDTreeBalancer>();
        case 3: return std::make_unique<ArithmeticMeanKDTreeBalancer>();
        case 4: return std::make_unique<MaxAxisKDTreeBalancer>();
        case 5: return std::make_unique<RotatingAxisKDTreeBalancer>();
        case 6: return std::make_unique<ObjectSAHKDTreeBalancer>();
        default: return nullptr;
        }
    }
}
