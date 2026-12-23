#pragma once

#include "../../partitioning/GeometryNode.h"
#include "MeshFacetSource.h"

#include <primitives.h>

namespace raytracer {
  using namespace vectorization;
  using namespace primitives;

  // A facet of a mesh as the KD-tree's balancers and traversers take it. It is one of the mesh's nodes, in the
  // facets' order, and holds nothing but where they are: 16 bytes per facet.
  struct MeshGeometryNode : GeometryNode {
    // the mesh's vertices, indices and nodes
    const MeshFacetSource *source;

    MeshGeometryNode() noexcept;

    explicit MeshGeometryNode(const MeshFacetSource &source) noexcept;

    // the facet's index: the node's place among the mesh's nodes
    [[nodiscard]] ASizeT index() const noexcept;

    // the facet's corners, from the mesh's vertices
    Facet corners() const noexcept;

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
