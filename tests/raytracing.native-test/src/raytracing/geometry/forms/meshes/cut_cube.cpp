#include "cut_cube.h"

#include "../../../common/TempFile.h"

#include <raytracing/geometry/partitioning/treebalancer/ObjectSAHKDTreeBalancer.h>
#include <raytracing/geometry/partitioning/treetraverser/WideKDTreeTraverser.h>

#include <fstream>
#include <vector>

namespace raytracer::test
{
    std::shared_ptr<Mesh> cutCube(const bool withTree)
    {
        TempFile file{".obj"};
        {
            std::ofstream out{file.path};
            out << "v -1 -1 -1\nv 1 -1 -1\nv 1 1 -1\nv -1 1 -1\nv -1 -1 1\nv 1 -1 1\nv 1 1 1\nv -1 1 1\n"
                   "vt 0 0\nvt 1 0\nvt 1 1\nvt 0 1\n"
                   "usemtl cut\nf 5/1 6/2 7/3 8/4\nf 2/2 1/1 4/4 3/3\n"
                   "usemtl whole\nf 6/1 2/2 3/3 7/4\nf 1/1 5/2 8/3 4/4\nf 8/1 7/2 3/3 4/4\nf 1/1 2/2 6/3 5/4\n";
        }
        auto mesh = withTree ? Mesh::loadFromObjFile(
                                   file.str(), std::make_unique<WideKDTreeTraverser<FacetIntersection>>(),
                                   std::make_unique<ObjectSAHKDTreeBalancer>()
                               )
                             : Mesh::loadFromObjFile(file.str(), nullptr, nullptr);
        Assert::AreEqual(ASizeT{12}, mesh->getFaceCount(), L"the cube's facets", LINE_INFO());
        Assert::IsTrue(mesh->isClosed(), L"closed", LINE_INFO());
        mesh->setCutout(1, std::make_shared<const CutoutMask>(2, 1, std::vector<UInt_8>{UInt_8{0}, UInt_8{255}}));
        return mesh;
    }
}
