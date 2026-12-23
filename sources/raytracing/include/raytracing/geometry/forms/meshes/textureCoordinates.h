#pragma once

#include <primitives.h>
#include <vectorization.h>

#include <vector>

namespace raytracer {
  // The facets' texture coordinates per corner (in x and y), from their corners' positions: the vertices by the
  // facets' indices
  void computeTexCoordsOrtho(
      const std::vector<vectorization::Float4> &vertices, const std::vector<vectorization::UInt3> &facetIndices,
      const vectorization::Float4 &sPlane, const vectorization::Float4 &tPlane,
      std::vector<primitives::FacetTexCoords4> &texCoords
  ) noexcept;

  void computeTexCoordsSpherical(
      const std::vector<vectorization::Float4> &vertices, const std::vector<vectorization::UInt3> &facetIndices,
      std::vector<primitives::FacetTexCoords4> &texCoords
  ) noexcept;
}
