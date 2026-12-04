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

    MeshGeometryNode();

    explicit MeshGeometryNode(ASizeT index, const Facet &facet);

    // GeometryNode interface

    AxisAlignedBoundingBox includeInBounding(const AxisAlignedBoundingBox& aabb) const override;

    bool overlaps(const AxisAlignedBoundingBox &aabb) const override;

    Float getIndividualIntersectionCosts() const override {
      return static_cast<Float>(39.795773);
    }

    // Intersectable<RayCast, FacetIntersection> interface

    Float findNearestIntersection(
        const RayCast &rayCast, const FacetIntersection *originIntersection, FacetIntersection &intersectionOut
    ) const override;

    Float findAnyIntersection(
        const RayCast &rayCast, const FacetIntersection *originIntersection, FacetIntersection &intersectionOut
    ) const override;
  };
}
