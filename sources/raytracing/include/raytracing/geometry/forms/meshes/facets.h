#pragma once

#include "../../partitioning/GeometryNode.h"
#include "../../partitioning/KDTreeTraverser.h"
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

  // Whether the facets close up into a solid's surface: each edge between two vertex positions run along by as many
  // facets one way as the other (vertices at the same position count as one, so that facets with points of their own
  // join too)
  [[nodiscard]] bool isClosedSurface(
      const std::vector<vectorization::Float4> &vertices, const std::vector<vectorization::UInt3> &facetIndices
  );

  void computeFacets(
      const std::vector<vectorization::Float4> &vertices, const std::vector<vectorization::UInt3> &facetIndices,
      std::vector<primitives::Facet> &facets
  );

  // The facets' and vertices' normals and the planes of the intersection test. Facets without area
  // (deformed ones; removeDegenerateFacets takes out a new mesh's) get zeros: they can't be hit and don't count in the
  // vertices' normals. weightedNormals holds each facet's weighted normals at its vertices, what those are summed of.
  void computeNormals(
      const std::vector<vectorization::Float4> &vertices, const std::vector<vectorization::UInt3> &facetIndices,
      const std::vector<primitives::Facet> &facets, std::vector<vectorization::Float4> &vertexNormals,
      std::vector<vectorization::Float4> &flatNormals, std::vector<primitives::FacetNormals> &smoothNormals,
      std::vector<primitives::FacetNormals> &planeNormals, std::vector<primitives::FacetNormals> &weightedNormals
  );

  // A geometry node per facet in facetNodes, one after the other, and the list of them that the tree's balancers and
  // the hits take: it points into facetNodes, which mustn't be resized while it is used
  void computeNodes(
      const std::vector<primitives::Facet> &facets, std::vector<MeshGeometryNode> &facetNodes, PGeometryNodeList &nodes
  );

  // The intersection on a facet at { u, v, distance, distance } along the ray, wherever that is
  void facetIntersectionAt(
      vectorization::ASizeT intersected, const vectorization::Float4 &uvAndDistance,
      const primitives::RayCast &rayCast, const std::vector<primitives::FacetTexCoords4> &texCoords,
      const std::vector<vectorization::Float4> &flatNormals, const std::vector<primitives::FacetNormals> &smoothNormals,
      const PGeometryNodeList &nodes, FacetIntersection &intersectionOut
  ) noexcept;

  [[nodiscard]] vectorization::Float computeFacetIntersection(
      vectorization::ASizeT intersected, const vectorization::Float4 &uvAndDistance,
      const primitives::RayCast &rayCast, const std::vector<primitives::FacetTexCoords4> &texCoords,
      const std::vector<vectorization::Float4> &flatNormals, const std::vector<primitives::FacetNormals> &smoothNormals,
      const PGeometryNodeList &nodes, FacetIntersection &intersectionOut
  ) noexcept;
}
