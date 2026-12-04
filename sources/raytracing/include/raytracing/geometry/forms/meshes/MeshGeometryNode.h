#pragma once

#include "../../partitioning/GeometryNode.h"

#include <primitives.h>

namespace raytracer {
  using namespace vectorization;
  using namespace primitives;

  struct MeshGeometryNode : GeometryNode {
    ASizeT index;

    // the facet in Mesh::facets, which the mesh doesn't resize while its nodes exist
    const Facet *facet;

    MeshGeometryNode() noexcept;

    explicit MeshGeometryNode(ASizeT index, const Facet &facet) noexcept;

    // GeometryNode interface

    AxisAlignedBoundingBox includeInBounding(const AxisAlignedBoundingBox& aabb) const noexcept override;

    [[nodiscard]] bool overlaps(const AxisAlignedBoundingBox &aabb) const noexcept override;

    [[nodiscard]] Float getIndividualIntersectionCosts() const noexcept override {
      return static_cast<Float>(39.795773);
    }

    // Intersectable<RayCast, FacetIntersection> interface

    [[nodiscard]] Float findNearestIntersection(
        const RayCast &rayCast, const FacetIntersection *originIntersection, FacetIntersection &intersectionOut
    ) const noexcept override;

    [[nodiscard]] Float findAnyIntersection(
        const RayCast &rayCast, const FacetIntersection *originIntersection, FacetIntersection &intersectionOut
    ) const noexcept override;
  };
}
