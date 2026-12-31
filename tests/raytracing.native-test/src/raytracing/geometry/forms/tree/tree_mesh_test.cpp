#include "raytracing_tests.h"

#include "../form_ray_checks.h"
#include "tree_kinds.h"

#include "raytracing/geometry/forms/meshes/Mesh.h"
#include "raytracing/geometry/forms/tree/grow_tree.h"
#include "raytracing/geometry/forms/tree/tree_facets.h"
#include "raytracing/geometry/partitioning/treebalancer/ObjectSAHKDTreeBalancer.h"
#include "raytracing/geometry/partitioning/treetraverser/WideKDTreeTraverser.h"

#include <vector>

namespace raytracer::test
{
    namespace
    {
        [[nodiscard]] std::unique_ptr<Mesh> meshOf(const TreeParameters& tree)
        {
            return Mesh::buildTreeMesh(
                treeFacets(growTree(tree), tree.leaves.shape, tree.leaves.width),
                std::make_unique<WideKDTreeTraverser<FacetIntersection>>(), std::make_unique<ObjectSAHKDTreeBalancer>()
            );
        }
    }

    TEST_CLASS(TreeMeshTest)
    {
        TEST_METHOD(hasNoFacetWithoutArea)
        {
            for (auto tree : treeKinds())
            {
                for (const auto seed : {1u, 2u, 3u, 4u})
                {
                    tree.seed = seed;
                    const auto skeleton = growTree(tree);
                    auto expected = skeleton.leafCount * facetsPerLeaf(tree.leaves.shape);
                    for (const auto& level : skeleton.levels)
                    {
                        expected += level.getCount()
                            * facetsPerStem(level.getSegments(), level.getSides(), &level == &skeleton.levels.front());
                    }
                    const auto mesh = meshOf(tree);
                    Assert::AreEqual(expected, mesh->getFaceCount(), L"every facet", LINE_INFO());
                    Assert::IsFalse(mesh->isSolid(), L"no solid", LINE_INFO());
                }
            }
        }

        TEST_METHOD(standsInTheGroundWithinItsBounds)
        {
            for (const auto& tree : treeKinds())
            {
                const auto mesh = meshOf(tree);
                const auto& bounds = mesh->getBounding();
                for (const auto& vertex : mesh->getVertices())
                {
                    Assert::IsTrue(
                        allTrue(zeroW(vertex) >= zeroW(bounds.minimum))
                        && allTrue(zeroW(vertex) <= zeroW(bounds.maximum)),
                        L"a vertex", LINE_INFO()
                    );
                }
                Assert::IsTrue(y(bounds.minimum) < Zero<Float>(), L"in the ground", LINE_INFO());
                Assert::IsTrue(
                    y(bounds.minimum) > static_cast<Float>(-0.1) * tree.height, L"not deep", LINE_INFO()
                );
            }
        }

        TEST_METHOD(barkIsTheObjectsMaterialAndLeavesTheirOwn)
        {
            auto tree = broadleaf();
            tree.levels.clear();
            tree.forks = 0;
            tree.wobble = Zero<Float>();
            tree.bend = Zero<Float>();
            tree.leaves.bare = static_cast<Float>(0.5);
            const auto mesh = meshOf(tree);
            Assert::AreEqual(One<ASizeT>(), mesh->getMaterials().size(), L"materials", LINE_INFO());
            Assert::AreEqual(
                std::string(Mesh::TreeLeavesMaterial), mesh->getMaterials()[0].name, L"the leaves'", LINE_INFO()
            );
            Assert::IsTrue(mesh->getMaterials()[0].translucency > Zero<Float>(), L"let light through", LINE_INFO());

            // the trunk from the side: once around u, its normals out
            const auto below = static_cast<Float>(2);
            for (const auto& side : {OneX<Float4>(), -OneX<Float4>(), OneZ<Float4>(), -OneZ<Float4>()})
            {
                const auto hit = nearestHit(
                    *mesh, rayCast(side * Float4(static_cast<Float>(5)) + Float4(0, below, 0, 1), -side)
                );
                Assert::AreEqual(Zero<UInt_32>(), hit.material, L"bark", LINE_INFO());
                Assert::IsTrue(dot3(hit.msSurfaceNormal, side) > static_cast<Float>(0.9), L"outwards", LINE_INFO());
                Assert::IsTrue(
                    x(hit.texCoords) >= Zero<Float>() && x(hit.texCoords) <= One<Float>(), L"around", LINE_INFO()
                );
            }
            // the leaves: every material a facet names
            auto leaves = Zero<ASizeT>();
            for (auto step = 0; step < 400; ++step)
            {
                const auto height = static_cast<Float>(4 + 0.01 * step);
                const auto cast = rayCast(
                    Float4(static_cast<Float>(5), height, static_cast<Float>(0.02), One<Float>()), -OneX<Float4>()
                );
                if (nearestDistance(*mesh, cast) < cast.maxDistance)
                {
                    leaves += nearestHit(*mesh, cast).material;
                }
            }
            Assert::IsTrue(leaves > Zero<ASizeT>(), L"leaves", LINE_INFO());

            tree.leaves.count = 0;
            Assert::IsTrue(meshOf(tree)->getMaterials().empty(), L"bare", LINE_INFO());
        }

        TEST_METHOD(aTrunkIsAsThickAsItsParametersSay)
        {
            auto tree = treeKinds().back();
            tree.detail = 64;
            const auto mesh = meshOf(tree);
            for (const auto share : {0.0, 0.3, 0.6, 0.9})
            {
                // (off the rings, whose edges a ray may pass)
                const auto height = static_cast<Float>(share) * tree.height + static_cast<Float>(1e-3);
                const auto from = Float4(static_cast<Float>(5), height, static_cast<Float>(1e-4), One<Float>());
                const auto distance = nearestDistance(*mesh, rayCast(from, -OneX<Float4>()));
                const auto flare = share == 0.0 ? One<Float>() + tree.flare : One<Float>();
                Assert::AreEqual(
                    tree.trunkRadius * flare * static_cast<Float>(1.0 - share), static_cast<Float>(5) - distance,
                    static_cast<Float>(2e-3), L"its radius", LINE_INFO()
                );
            }
            Assert::AreEqual(tree.height, y(mesh->getBounding().maximum), static_cast<Float>(1e-4), L"tip",
                             LINE_INFO());
        }
    };
}
