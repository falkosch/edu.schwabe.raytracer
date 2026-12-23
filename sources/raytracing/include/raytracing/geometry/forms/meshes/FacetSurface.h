#pragma once

#include <primitives.h>
#include <vectorization.h>

namespace raytracer {
  using namespace vectorization;
  using namespace primitives;

  // What a hit reads of its facet, side by side in one cache line (two in double precision): the corners' normals
  // with their texture coordinates, as the barycentric interpolation takes them (the first corner's values and the
  // other two's differences from them: baryCenter's own subtractions, done once). The facet's flat normal is its
  // first plane's (the leaf blocks' or facetPlanes'), divided by the length kept here: the same value as normalize3
  // of it.
  struct alignas(64) [[nodiscard]] FacetSurface {
    // The smooth normals in x, y and z, the texture coordinate u in w: the first corner's, then the second and the
    // third corner's less the first's
    Float4 first, toSecond, toThird;

    // The texture coordinate v, the first corner's in x, the second and the third corner's less the first's in y and
    // z; the length of the facet's plane normal in w
    Float4 vAndNormalLength;

    FacetSurface() noexcept;

    // planeNormal: the facet's unnormalized flat normal (its first plane); zero for a facet without area
    explicit FacetSurface(
        const FacetNormals &smoothNormals, const FacetTexCoords4 &texCoords, const Float4 &planeNormal
    ) noexcept;

    // other normals, as after a deformation; the texture coordinates stay
    void setNormals(const FacetNormals &smoothNormals, const Float4 &planeNormal) noexcept;
  };
}
