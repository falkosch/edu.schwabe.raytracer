#pragma once

#include <vectorization.h>

#include <string>
#include <vector>

namespace benchmarks
{
    using namespace vectorization;

    // Waves, twists, bends and crumples the meshes frame by frame and back (Mesh::deform), and times the frames against
    // new KD-trees, and the rays in the deformed mesh's tree against a new one's. File names as for runMeshBenchmarks.
    void runDeformationBenchmarks(const std::vector<std::string>& meshFiles, ASizeT repetitions);
}
