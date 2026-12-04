#include "raytracing/geometry/partitioning/KDTreeBuildParameters.h"
#include "../../../stdafx.h"

namespace raytracer
{
    KDTreeBuildParameters::KDTreeBuildParameters() noexcept : costParameters(), maxNodesSize(), maxTreeDepth()
    {
    }
}