#pragma once

#include <string>
#include <vector>

namespace benchmarks
{
  // The bytes per facet that the meshes hold, by what they are for (Mesh::getMemory) and as operator new handed them
  // out, with the object SAH (each facet in one leaf) and with a balancer whose planes split the facets. File names
  // are relative to the working directory (the data/ folder); .obj files load as OBJ files, .gltf and .glb files as
  // glTF files, others as OFF files.
  void runMeshMemoryBenchmarks(const std::vector<std::string>& meshFiles);
}
