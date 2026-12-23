#pragma once

#include <vectorization.h>

namespace raytracer {
  using namespace vectorization;

  struct MeshGeometryNode;

  // Where a mesh's geometry nodes find their facets: the mesh's vertices, the facets' indices into them and the
  // nodes themselves, one per facet in the facets' order (a node's place among them is its facet's index). The mesh
  // keeps it where it is and in step with its arrays while its nodes exist.
  struct MeshFacetSource {
    const Float4 *vertices{};
    const UInt3 *indices{};
    const MeshGeometryNode *nodes{};
  };
}
