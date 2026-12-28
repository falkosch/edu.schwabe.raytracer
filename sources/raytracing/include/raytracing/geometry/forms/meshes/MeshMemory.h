#pragma once

#include <vectorization.h>

namespace raytracer {
  using namespace vectorization;

  // The bytes a mesh holds, by what they are for: its arrays' elements, without the heap's overhead, unused capacity
  // and its materials' strings (Mesh::getMemory)
  struct [[nodiscard]] MeshMemory {
    // the vertices
    ASizeT vertices{};
    // the facets' indices into the vertices
    ASizeT facets{};
    // what a hit reads of its facet: normals, texture coordinates, the material's number, with a normal map tangents
    ASizeT hits{};
    // the planes of the single-facet test, where the mesh keeps them
    ASizeT planes{};
    // the planes in the leaves' order, in blocks
    ASizeT leaves{};
    // the facets' geometry nodes, and the list of them where the mesh keeps it
    ASizeT nodes{};
    // the KD-tree
    ASizeT tree{};
    // what deform() keeps from call to call
    ASizeT deformation{};

    [[nodiscard]] ASizeT total() const noexcept {
      return vertices + facets + hits + planes + leaves + nodes + tree + deformation;
    }
  };
}
