#include "raytracing/geometry/forms/meshes/textureCoordinates.h"
#include "../../../../stdafx.h"
#include "raytracing/geometry/forms/meshes/facets.h"

namespace raytracer {
  void computeTexCoordsOrtho(
      const std::vector<Float4> &vertices, const std::vector<UInt3> &facetIndices, const Float4 &sPlane,
      const Float4 &tPlane, std::vector<FacetTexCoords4> &texCoords
  ) noexcept {
    texCoords.resize(facetIndices.size());

#pragma omp parallel for
    for (auto i = int{0}; i < static_cast<int>(facetIndices.size()); i++) {
      const auto index = static_cast<ASizeT>(i);
      const auto facet = facetCorners(vertices, facetIndices[index]);
      texCoords[index] = FacetTexCoords4{
          Float4{dot(facet.v0, sPlane), dot(facet.v0, tPlane)}, Float4{dot(facet.v1, sPlane), dot(facet.v1, tPlane)},
          Float4{dot(facet.v2, sPlane), dot(facet.v2, tPlane)}
      };
    }
  }

  void computeTexCoordsSpherical(
      const std::vector<Float4> &vertices, const std::vector<UInt3> &facetIndices,
      std::vector<FacetTexCoords4> &texCoords
  ) noexcept {
    texCoords.resize(facetIndices.size());

#pragma omp parallel for
    for (auto i = int{0}; i < static_cast<int>(facetIndices.size()); i++) {
      const auto index = static_cast<ASizeT>(i);

      // the corners' directions from the origin, a corner per lane (the fourth lane the third corner again)
      const auto facet = facetCorners(vertices, facetIndices[index]);
      const auto corners = transpose(MFloat4x4{facet.v0, facet.v1, facet.v2, facet.v2});
      const auto &xs = corners.row0;
      const auto &ys = corners.row1;
      const auto &zs = corners.row2;

      // u by the angle around the y axis, v by the one from the axis's lower end; a corner at the origin, which has no
      // direction, gets the angles 0
      auto us = (atan2(xs, zs) + Pi<Float4>()) * RadianToUniform<Float4>();
      const auto vs = atan2(-ys, sqrt(xs * xs + zs * zs)) * ReciprocalPi<Float4>();

      // u jumps from 1 to 0 at the negative x axis. A facet across it has corners on both sides, more than half a turn
      // apart: those just after the jump go on beyond 1, so that the texture doesn't run backwards over the facet
      us = select((max3v(us) - min3v(us) > Half<Float4>()) & (us < Half<Float4>()), us + One<Float4>(), us);

      const auto rows = transpose(MFloat4x4{us, vs, Zero<Float4>(), Zero<Float4>()});
      texCoords[index] = FacetTexCoords4{rows.row0, rows.row1, rows.row2};
    }
  }
}
