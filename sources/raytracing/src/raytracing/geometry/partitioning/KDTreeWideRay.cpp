#include "raytracing/geometry/partitioning/KDTreeWideRay.h"
#include "../../../stdafx.h"

namespace raytracer
{
    KDTreeWideRay::KDTreeWideRay(const Ray& ray) noexcept
        : originX(KDTreeWideLanes{xxxx(ray.origin)}), originY(KDTreeWideLanes{yyyy(ray.origin)}),
          originZ(KDTreeWideLanes{zzzz(ray.origin)}), reciprocalX(KDTreeWideLanes{xxxx(ray.reciprocalDirection)}),
          reciprocalY(KDTreeWideLanes{yyyy(ray.reciprocalDirection)}),
          reciprocalZ(KDTreeWideLanes{zzzz(ray.reciprocalDirection)})
    {
        const auto signs = static_cast<ASizeT>(isNegative(ray.reciprocalDirection));
        entryX = signs & ASizeT{1};
        entryY = ASizeT{2} + (signs >> 1 & ASizeT{1});
        entryZ = ASizeT{4} + (signs >> 2 & ASizeT{1});
    }
}
