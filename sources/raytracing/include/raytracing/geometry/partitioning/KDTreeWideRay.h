#pragma once

#include "KDTreeWideLanes.h"

#include <primitives.h>

namespace raytracer
{
    using namespace vectorization;
    using namespace primitives;

    // A ray's origin and reciprocal direction, each component broadcast to all lanes, for the wide node test, and the
    // indices of the planes (KDTreeWideNode::planes) by which it enters the boxes' slabs, told by the direction's
    // signs: it leaves them by the other plane of each pair, at the index ^ 1.
    struct KDTreeWideRay
    {
        KDTreeWideLanes originX, originY, originZ, reciprocalX, reciprocalY, reciprocalZ;
        ASizeT entryX, entryY, entryZ;

        explicit KDTreeWideRay(const Ray& ray) noexcept;
    };
}
