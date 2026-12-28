#pragma once

#include "../../partitioning/GeometryNode.h"
#include "../../partitioning/KDTreeTraverser.h"
#include "FacetSurface.h"
#include "MeshGeometryNode.h"

#include <primitives.h>
#include <vectorization.h>

#include <cstdint>
#include <vector>

namespace raytracer {
  // Removes the facets without area (coincident or collinear vertices, up to rounding): they can't be hit, and their
  // normal is zero or noise. Returns the number of removed facets; kept, where given, gets the places the remaining
  // facets had before, in their order (for what a file tells per facet).
  [[nodiscard]] vectorization::ASizeT removeDegenerateFacets(
      const std::vector<vectorization::Float4> &vertices, std::vector<vectorization::UInt3> &facetIndices,
      std::vector<std::uint32_t> *kept = nullptr
  );

  // For each vertex the number of the first one at its position (in the order of the coordinates; vertices that share a
  // position have the same)
  [[nodiscard]] std::vector<std::uint32_t> positionNumbers(const std::vector<vectorization::Float4>& vertices);

  // Whether the facets close up into a solid's surface: each edge between two vertex positions run along by as many
  // facets one way as the other (vertices at the same position count as one, so that facets with points of their own
  // join too)
  [[nodiscard]] bool isClosedSurface(
      const std::vector<vectorization::Float4> &vertices, const std::vector<vectorization::UInt3> &facetIndices
  );

  // A facet's corners, from the vertices by its indices
  primitives::Facet facetCorners(
      const std::vector<vectorization::Float4> &vertices, const vectorization::UInt3 &indices
  ) noexcept;

  // The corners of all facets
  void computeFacets(
      const std::vector<vectorization::Float4> &vertices, const std::vector<vectorization::UInt3> &facetIndices,
      std::vector<primitives::Facet> &facets
  );

  // The facets' and vertices' normals and the planes of the intersection test. Facets without area
  // (deformed ones; removeDegenerateFacets takes out a new mesh's) get zeros: they can't be hit and don't count in the
  // vertices' normals. weightedNormals holds each facet's weighted normals at its vertices, what those are summed of.
  // With surfaces (one per facet), the smooth normals and the planes' lengths go into them (FacetSurface::setNormals)
  // and smoothNormals stays as it is: a deformation's normals, without a pass of their own.
  void computeNormals(
      const std::vector<vectorization::Float4> &vertices, const std::vector<vectorization::UInt3> &facetIndices,
      std::vector<vectorization::Float4> &vertexNormals,
      std::vector<vectorization::Float4> &flatNormals, std::vector<primitives::FacetNormals> &smoothNormals,
      std::vector<primitives::FacetNormals> &planeNormals, std::vector<primitives::FacetNormals> &weightedNormals,
      std::vector<FacetSurface> *surfaces = nullptr
  );

  // A geometry node per facet in facetNodes, one after the other, which find their facets by the source (set here
  // to the vertices, the indices and the nodes: none of the three may be resized while the nodes are used)
  void computeNodes(
      const std::vector<vectorization::Float4> &vertices, const std::vector<vectorization::UInt3> &facetIndices,
      MeshFacetSource &source, std::vector<MeshGeometryNode> &facetNodes
  );

  // The list of the nodes that the tree's balancers take: it points into facetNodes
  void listNodes(std::vector<MeshGeometryNode> &facetNodes, PGeometryNodeList &nodes);

  // The planes of the facet's intersection test (nearestIntersectionHavel): zeros for a facet without area, which no
  // ray hits. The first plane's normal is the facet's flat normal, unnormalized.
  primitives::FacetNormals facetPlanes(const primitives::Facet &facet) noexcept;

  // The planes of all facets (facetPlanes), as computeNormals gives them
  void computePlanes(
      const std::vector<vectorization::Float4> &vertices, const std::vector<vectorization::UInt3> &facetIndices,
      std::vector<primitives::FacetNormals> &planeNormals
  );

  // The intersection on a facet at { u, v, distance, distance } along the ray, wherever that is. planeNormal is the
  // facet's unnormalized flat normal (its first plane's x, y and z, w zero); node the facet's geometry node.
  void facetIntersectionAt(
      const FacetSurface &surface, const vectorization::Float4 &planeNormal,
      const vectorization::Float4 &uvAndDistance, const primitives::RayCast &rayCast, const GeometryNode *node,
      FacetIntersection &intersectionOut
  ) noexcept;
}
