#include "raytracing_tests.h"

#include <raytracing/common/float_array.h>

#include "raytracing/geometry/forms/Box.h"
#include "raytracing/geometry/forms/Sphere.h"
#include "raytracing/geometry/forms/meshes/Mesh.h"
#include "raytracing/geometry/partitioning/DynamicKDTree.h"
#include "raytracing/geometry/partitioning/treebalancer/BruteForceSAHKDTreeBalancer.h"
#include "raytracing/geometry/partitioning/treebalancer/MedianKDTreeBalancer.h"
#include "raytracing/geometry/partitioning/treebalancer/ObjectSAHKDTreeBalancer.h"
#include "raytracing/geometry/partitioning/treetraverser/NaiveKDTreeTraverser.h"
#include "raytracing/geometry/partitioning/treetraverser/WideKDTreeTraverser.h"
#include "raytracing/scene/Scene.h"

#include <algorithm>
#include <random>
#include <span>
#include <utility>
#include <vector>

namespace raytracer::test
{
    TEST_CLASS(DynamicKDTreeTest)
    {
        using Wide = WideKDTreeTraverser<SceneIntersection>;
        using Naive = NaiveKDTreeTraverser<SceneIntersection>;

        // Random spheres and boxes between -1 and 1, every tenth large enough to lie in many leaves
        struct Objects
        {
            std::vector<std::unique_ptr<SceneObject>> owned;
            PGeometryNodeList nodes;
            std::vector<Float3> positions;
            std::mt19937 random{7};

            explicit Objects(const int count)
            {
                for (auto i = Zero<int>(); i < count; ++i)
                {
                    auto object = std::make_unique<SceneObject>("object " + std::to_string(i));
                    if (i % 2 == 0)
                    {
                        object->setForm(std::make_unique<Sphere>());
                    }
                    else
                    {
                        object->setForm(std::make_unique<Box>());
                    }
                    object->scale(Float3(i % 10 == 0 ? static_cast<Float>(0.4) : static_cast<Float>(0.04)));
                    object->rotate(vector(static_cast<Float>(90)));
                    positions.push_back(vector(One<Float>()));
                    object->translate(positions.back());
                    nodes.push_back(object.get());
                    owned.push_back(std::move(object));
                }
            }

            // drawn as floats, so that both precisions test the same scenes (as doubles, they draw other numbers)
            Float uniform(const Float range)
            {
                const auto limit = static_cast<float>(range);
                return static_cast<Float>(std::uniform_real_distribution<float>{-limit, limit}(random));
            }

            Float3 vector(const Float range)
            {
                const auto x = uniform(range), y = uniform(range), z = uniform(range);
                return Float3(x, y, z);
            }
        };

        // The distance of the nearest hit and the object there, from testing every object
        static std::pair<Float, const ObjectGeometry*> nearestHit(const Scene& scene, RayCast rayCast)
        {
            const ObjectGeometry* hit = nullptr;
            for (const auto& object : scene.getSceneObjects())
            {
                auto intersection = FacetIntersection();
                const auto distance = object->findNearestIntersection(rayCast, nullptr, intersection);
                if (distance < rayCast.maxDistance)
                {
                    rayCast.maxDistance = distance;
                    hit = object.get();
                }
            }
            return {rayCast.maxDistance, hit};
        }

        // Compares the hits of random rays in the scene's graph with those of testing every object.
        static void assertRightHits(const Scene& scene, const wchar_t* const message)
        {
            std::mt19937 random{11};
            std::uniform_real_distribution<float> unit{-1.f, 1.f};
            const auto next = [&] { return static_cast<Float>(unit(random)); };
            auto hits = Zero<int>();
            for (auto i = Zero<int>(); i < 500; ++i)
            {
                const auto ox = next(), oy = next(), oz = next();
                const auto dx = next(), dy = next(), dz = next();
                const RayCast rayCast{
                    Ray{Float4{ox, oy, oz, One<Float>()} * oneW(Two<Float4>()),
                        normalize3(Float4{dx, dy, dz, Zero<Float>()})},
                    Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(10)
                };
                const auto [expectedDistance, expectedObject] = nearestHit(scene, rayCast);
                hits += expectedObject ? 1 : 0;

                auto intersection = SceneIntersection();
                Assert::AreEqual(
                    expectedDistance, scene.findNearestIntersection(rayCast, nullptr, intersection), message, LINE_INFO()
                );
                Assert::IsTrue(!expectedObject || expectedObject == intersection.object, message, LINE_INFO());
                Assert::AreEqual(
                    expectedObject != nullptr,
                    scene.findAnyIntersection(rayCast, nullptr, intersection) < rayCast.maxDistance, message, LINE_INFO()
                );
            }
            Assert::IsTrue(hits > 100, L"rays that hit something", LINE_INFO());
        }

        // Moves and turns objects of a scene 50 times, others each time, by up to the step but within the scene's space,
        // and updates the scene's graph.
        template <typename Traverser, typename Balancer>
        static void assertRightHitsAfterMoves(const ASizeT movedObjects, const Float step)
        {
            Objects objects{300};
            Scene scene{std::make_unique<Traverser>(), std::make_unique<Balancer>()};
            std::vector<ASizeT> order;
            for (auto& object : objects.owned)
            {
                order.push_back(order.size());
                scene.getSceneObjects().push_back(std::move(object));
            }
            scene.buildSceneGraph();

            for (auto move = Zero<int>(); move < 50; ++move)
            {
                std::ranges::shuffle(order, objects.random);
                std::vector<SceneObject*> moved;
                for (const auto index : std::span(order).first(movedObjects))
                {
                    auto& position = objects.positions[index];
                    const auto target = clamp(position + objects.vector(step), NegativeOne<Float3>(), One<Float3>());
                    auto* const object = scene.getSceneObjects()[index].get();
                    object->translate(target - position);
                    object->rotate(objects.vector(static_cast<Float>(20)));
                    position = target;
                    moved.push_back(object);
                }
                scene.updateSceneGraph(moved);

                const auto& graph = *scene.getSceneGraph();
                Assert::IsTrue(graph.depth() <= KDTreeRoot::MaxDepth, L"fits the traversal stacks", LINE_INFO());
                for (const auto& leaf : graph.leaves)
                {
                    Assert::IsTrue(leaf.count > 0u, L"no empty leaf", LINE_INFO());
                }
                if (move % 10 == 9)
                {
                    assertRightHits(scene, L"in the updated graph");
                }
            }
            scene.buildSceneGraph();
            assertRightHits(scene, L"in a new one");
        }

        // how many leaves hold the geometry
        static ASizeT references(const KDTreeRoot& root, const GeometryNode* const geometry)
        {
            return static_cast<ASizeT>(std::ranges::count(root.leafGeometry, geometry));
        }

        static void assertEqualBoxes(
            const AxisAlignedBoundingBox& expected, const AxisAlignedBoundingBox& actual, const wchar_t* const message
        )
        {
            Assert::IsTrue(
                allTrue3((expected.minimum == actual.minimum) & (expected.maximum == actual.maximum)), message, LINE_INFO()
            );
        }

    public:
        TEST_METHOD(hitsAreRightAfterOneObjectDrifts)
        {
            assertRightHitsAfterMoves<Wide, BruteForceSAHKDTreeBalancer>(ASizeT{1}, static_cast<Float>(0.05));
        }

        TEST_METHOD(hitsAreRightAfterSomeObjectsDrift)
        {
            assertRightHitsAfterMoves<Wide, BruteForceSAHKDTreeBalancer>(ASizeT{20}, static_cast<Float>(0.05));
            assertRightHitsAfterMoves<Naive, BruteForceSAHKDTreeBalancer>(ASizeT{20}, static_cast<Float>(0.05));
        }

        TEST_METHOD(hitsAreRightAfterSomeObjectsJump)
        {
            assertRightHitsAfterMoves<Wide, BruteForceSAHKDTreeBalancer>(ASizeT{20}, Two<Float>());
            assertRightHitsAfterMoves<Wide, MedianKDTreeBalancer>(ASizeT{20}, Two<Float>());
            assertRightHitsAfterMoves<Wide, ObjectSAHKDTreeBalancer>(ASizeT{20}, Two<Float>());
        }

        TEST_METHOD(hitsAreRightAfterAllObjectsMove)
        {
            assertRightHitsAfterMoves<Wide, BruteForceSAHKDTreeBalancer>(ASizeT{300}, static_cast<Float>(0.05));
            assertRightHitsAfterMoves<Naive, MedianKDTreeBalancer>(ASizeT{300}, Two<Float>());
        }

        TEST_METHOD(sceneGraphFollowsADeformedMesh)
        {
            Objects objects{300};
            Scene scene{std::make_unique<Wide>(), std::make_unique<BruteForceSAHKDTreeBalancer>()};
            for (auto& object : objects.owned)
            {
                scene.getSceneObjects().push_back(std::move(object));
            }
            // two objects share the mesh, one of them turned and higher (no faces in one plane)
            const auto mesh = Mesh::buildCubeMesh(
                std::make_unique<WideKDTreeTraverser<FacetIntersection>>(), std::make_unique<ObjectSAHKDTreeBalancer>()
            );
            std::vector<SceneObject*> deformed;
            for (const auto turn : floatArray({0, 30}))
            {
                auto object = std::make_unique<SceneObject>("mesh turned by " + std::to_string(turn));
                object->setForm(mesh.get());
                object->scale(Float3(static_cast<Float>(0.2)));
                object->rotate(Float3(Zero<Float>(), turn, Zero<Float>()));
                object->translate(
                    Float3(-Half<Float>(), Two<Float>() + static_cast<Float>(0.01) * turn, Zero<Float>())
                );
                deformed.push_back(object.get());
                scene.getSceneObjects().push_back(std::move(object));
            }
            scene.buildSceneGraph();

            // down past the other objects, onto the meshes where they reach only once deformed
            const RayCast rayCast{
                Ray{Float4(One<Float>(), static_cast<Float>(5), static_cast<Float>(0.01), One<Float>()),
                    -OneY<Float4>()},
                cullingOrientationToMask(0), Size2(0, 0), static_cast<Float>(3.5)
            };
            auto intersection = SceneIntersection();
            Assert::AreEqual(
                static_cast<Float>(3.5), scene.findNearestIntersection(rayCast, nullptr, intersection), L"beside",
                LINE_INFO()
            );

            const auto rest = mesh->getVertices();
            auto stretched = rest;
            for (auto& vertex : stretched)
            {
                vertex *= Float4(static_cast<Float>(20), One<Float>(), One<Float>(), One<Float>());
            }
            for (const auto rebuild : {false, true})
            {
                mesh->deform(stretched);
                if (rebuild)
                {
                    scene.buildSceneGraph();
                }
                else
                {
                    scene.updateSceneGraph(deformed);
                }
                Assert::AreEqual(
                    static_cast<Float>(2.9), scene.findNearestIntersection(rayCast, nullptr, intersection),
                    static_cast<Float>(1e-4), L"the stretched mesh", LINE_INFO()
                );
                Assert::IsTrue(intersection.object == deformed[0], L"the one along x", LINE_INFO());
                assertRightHits(scene, L"with the stretched meshes");

                mesh->deform(rest);
                scene.updateSceneGraph(deformed);
                Assert::AreEqual(
                    static_cast<Float>(3.5), scene.findNearestIntersection(rayCast, nullptr, intersection),
                    L"beside again", LINE_INFO()
                );
            }
        }

        TEST_METHOD(splitsFartherThanAMeshsTree)
        {
            // few objects, apart from each other: a mesh's facets would share a leaf
            Objects objects{16};
            for (auto i = Zero<ASizeT>(); i < objects.owned.size(); ++i)
            {
                objects.owned[i]->translate(
                    Float3(static_cast<Float>(10) * static_cast<Float>(i), Zero<Float>(), Zero<Float>())
                );
            }
            const BruteForceSAHKDTreeBalancer balancer{};
            const DynamicKDTree tree{balancer, objects.nodes};
            Assert::AreEqual(ASizeT{1}, balancer.build(objects.nodes)->nodeCount(), L"one leaf", LINE_INFO());
            for (const auto& leaf : tree.root().leaves)
            {
                Assert::IsTrue(leaf.count <= DynamicKDTree::MaxLeafSize, L"small leaves", LINE_INFO());
            }
        }

        TEST_METHOD(movedGeometryLeavesAllItsLeaves)
        {
            Objects objects{300};
            auto* const large = objects.owned.front().get();
            large->scale(Two<Float3>());
            const BruteForceSAHKDTreeBalancer balancer{};
            DynamicKDTree tree{balancer, objects.nodes};
            Assert::IsTrue(references(tree.root(), large) > ASizeT{1}, L"it straddles splits", LINE_INFO());

            // out of the others' space
            large->translate(Float3(static_cast<Float>(10), Zero<Float>(), Zero<Float>()));
            const std::vector<GeometryNode*> moved{large};
            Assert::IsTrue(tree.update(moved), L"updated", LINE_INFO());
            Assert::AreEqual(ASizeT{1}, references(tree.root(), large), L"whole in one leaf", LINE_INFO());
            for (const auto* other : objects.nodes)
            {
                Assert::IsTrue(references(tree.root(), other) >= ASizeT{1}, L"the others stay", LINE_INFO());
            }
            assertEqualBoxes(
                KDTreeBounding::findMinimumBoundingOfGeometry(objects.nodes), tree.root().rootBounding,
                L"the root's box follows"
            );
        }

        TEST_METHOD(boxesShrinkAsGeometryLeaves)
        {
            Objects objects{64};
            auto* const runaway = objects.owned[1].get();
            runaway->translate(Float3(static_cast<Float>(10), Zero<Float>(), Zero<Float>()));
            const BruteForceSAHKDTreeBalancer balancer{};
            DynamicKDTree tree{balancer, objects.nodes};

            runaway->translate(Float3(static_cast<Float>(-10), Zero<Float>(), Zero<Float>()));
            const std::vector<GeometryNode*> moved{runaway};
            tree.update(moved);
            assertEqualBoxes(
                KDTreeBounding::findMinimumBoundingOfGeometry(objects.nodes), tree.root().rootBounding,
                L"nothing is out there anymore"
            );
        }

        TEST_METHOD(aSingleObjectTakesTheTreeAlong)
        {
            Objects objects{1};
            const BruteForceSAHKDTreeBalancer balancer{};
            DynamicKDTree tree{balancer, objects.nodes};

            objects.owned.front()->translate(Float3(One<Float>(), Two<Float>(), static_cast<Float>(3)));
            tree.update(objects.nodes);
            Assert::AreEqual(ASizeT{1}, tree.root().nodeCount(), L"a leaf", LINE_INFO());
            Assert::AreEqual(ASizeT{1}, references(tree.root(), objects.nodes.front()), L"that holds it", LINE_INFO());
            assertEqualBoxes(
                KDTreeBounding::findMinimumBoundingOfGeometry(objects.nodes), tree.root().rootBounding, L"where it is"
            );
        }

        TEST_METHOD(movedGeometryThatIsntInTheTreeIsLeftOut)
        {
            Objects objects{40};
            Objects others{3};
            const BruteForceSAHKDTreeBalancer balancer{};
            DynamicKDTree tree{balancer, objects.nodes};
            auto moved = others.nodes;
            objects.owned[5]->translate(Float3(static_cast<Float>(0.3), Zero<Float>(), Zero<Float>()));
            moved.push_back(objects.nodes[5]);
            tree.update(moved);
            for (const auto* const other : others.nodes)
            {
                Assert::AreEqual(Zero<ASizeT>(), references(tree.root(), other), L"not in the tree", LINE_INFO());
            }
            Assert::AreEqual(ASizeT{1}, references(tree.root(), objects.nodes[5]), L"moved", LINE_INFO());
            assertEqualBoxes(
                KDTreeBounding::findMinimumBoundingOfGeometry(objects.nodes), tree.root().rootBounding, L"its bounds"
            );
        }

        TEST_METHOD(geometryThatStaysKeepsTheTree)
        {
            Objects objects{300};
            const BruteForceSAHKDTreeBalancer balancer{};
            DynamicKDTree tree{balancer, objects.nodes};
            const auto leafGeometry = tree.root().leafGeometry;
            Assert::AreEqual(One<Float>(), tree.costRatio(), L"as built", LINE_INFO());

            Assert::IsTrue(tree.update(objects.nodes), L"nothing to build", LINE_INFO());
            Assert::IsTrue(leafGeometry == tree.root().leafGeometry, L"the same leaves", LINE_INFO());
            Assert::AreEqual(One<Float>(), tree.costRatio(), L"the same cost", LINE_INFO());
        }

        TEST_METHOD(buildsAnewWhereTheTreeGotTooExpensive)
        {
            // a fifth of a small cluster flies apart: its tree's cost grows with the areas of the boxes
            Objects objects{300};
            const BruteForceSAHKDTreeBalancer balancer{};
            DynamicKDTree tree{balancer, objects.nodes};
            for (const auto& object : std::span(objects.owned).first(60))
            {
                object->translate(objects.vector(static_cast<Float>(20)));
            }
            Assert::IsFalse(tree.update(objects.nodes), L"built anew", LINE_INFO());
            Assert::AreEqual(One<Float>(), tree.costRatio(), L"and measured anew", LINE_INFO());
            const DynamicKDTree fresh{balancer, objects.nodes};
            Assert::IsTrue(
                fresh.root().leafGeometry == tree.root().leafGeometry, L"the balancer's tree", LINE_INFO()
            );
        }

        TEST_METHOD(buildsAnewWhereMuchMovedAtOnce)
        {
            // small steps, which leave the tree's cost about as it was
            Objects objects{300};
            const BruteForceSAHKDTreeBalancer balancer{};
            DynamicKDTree tree{balancer, objects.nodes};
            const auto move = [&](const ASizeT count)
            {
                for (const auto& object : std::span(objects.owned).first(count))
                {
                    object->translate(objects.vector(static_cast<Float>(0.001)));
                }
                return tree.update(objects.nodes);
            };
            Assert::IsTrue(move(75), L"a quarter: updated", LINE_INFO());
            Assert::IsTrue(tree.costRatio() != One<Float>(), L"not built", LINE_INFO());
            Assert::IsFalse(move(76), L"more: built anew", LINE_INFO());
            Assert::AreEqual(One<Float>(), tree.costRatio(), L"and measured anew", LINE_INFO());
            const DynamicKDTree fresh{balancer, objects.nodes};
            Assert::IsTrue(
                fresh.root().leafGeometry == tree.root().leafGeometry, L"the balancer's tree", LINE_INFO()
            );
        }

        TEST_METHOD(buildsAnewWhereTheTreeGotTooDeep)
        {
            // Equal boxes become nested ones, each a bit smaller than the one around it. Rays rarely meet the inner
            // ones, so the tree gets much cheaper, but a chain of levels, too deep for the traversal stacks.
            std::vector<std::unique_ptr<SceneObject>> objects;
            PGeometryNodeList nodes;
            for (auto i = Zero<int>(); i < 400; ++i)
            {
                objects.push_back(std::make_unique<SceneObject>("box " + std::to_string(i)));
                objects.back()->setForm(std::make_unique<Box>());
                nodes.push_back(objects.back().get());
            }
            const BruteForceSAHKDTreeBalancer balancer{};
            DynamicKDTree tree{balancer, nodes};

            // (a quarter of them at a time: more at once build the tree anew anyway)
            auto size = One<Float>();
            auto updated = true;
            for (auto first = Zero<ASizeT>(); first < objects.size(); first += 100)
            {
                for (const auto& object : std::span(objects).subspan(first, 100))
                {
                    object->scale(Float3(size));
                    size *= static_cast<Float>(0.93);
                }
                updated = tree.update(nodes) && updated;
            }
            Assert::IsFalse(updated, L"built anew", LINE_INFO());
            Assert::AreEqual(One<Float>(), tree.costRatio(), L"and measured anew", LINE_INFO());
            Assert::IsTrue(tree.root().depth() <= KDTreeRoot::MaxDepth, L"fits the stacks", LINE_INFO());
            for (const auto* node : nodes)
            {
                Assert::IsTrue(references(tree.root(), node) >= ASizeT{1}, L"holds everything", LINE_INFO());
            }
        }
    };
}
