#pragma once

#include "../FacetIntersection.h"

#include <primitives.h>

#include <span>
#include <vector>

namespace raytracer {
  using namespace vectorization;
  using namespace primitives;

  struct GeometryNode : Intersectable<RayCast, FacetIntersection> {
    ~GeometryNode() override;

    virtual AxisAlignedBoundingBox includeInBounding(const AxisAlignedBoundingBox &aabb) const noexcept = 0;

    [[nodiscard]] virtual bool overlaps(const AxisAlignedBoundingBox &aabb) const noexcept = 0;

    // benchmarked intersection costs in cpu cycles
    [[nodiscard]] virtual Float getIndividualIntersectionCosts() const noexcept = 0;
  };

  typedef std::vector<GeometryNode *, AlignedAllocator<GeometryNode *>> PGeometryNodeList;

  // the geometry nodes of one KD-tree leaf (or any other list of them), without owning them
  using GeometryNodeSpan = std::span<GeometryNode *const>;
}
