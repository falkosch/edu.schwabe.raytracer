#include "raytracing_tests.h"

#include "../../common/TempFile.h"

#include "raytracing/geometry/forms/meshes/Mesh.h"
#include "raytracing/geometry/partitioning/treebalancer/ArithmeticMeanKDTreeBalancer.h"
#include "raytracing/geometry/partitioning/treebalancer/BruteForceSAHKDTreeBalancer.h"
#include "raytracing/geometry/partitioning/treebalancer/MaxAxisKDTreeBalancer.h"
#include "raytracing/geometry/partitioning/treebalancer/MedianKDTreeBalancer.h"
#include "raytracing/geometry/partitioning/treetraverser/NaiveKDTreeTraverser.h"

#include <fstream>
#include <omp.h>
#include <random>

namespace raytracer::test {
  // KDTreeBalancer::build() defaults maxNodesSize to 16, so any input <=16 primitives stays a leaf.
  // Tests that need a split must use > 16 primitives.
  TEST_CLASS(BalancerTest) {
    struct BoxStorage {
      std::vector<std::unique_ptr<Box>> owned;
      PGeometryNodeList nodes;

      void add(const Float4 &min, const Float4 &max) {
        auto box = std::make_unique<Box>(min, max);
        nodes.push_back(box.get());
        owned.push_back(std::move(box));
      }
    };

    static BoxStorage manyBoxesAlongX(int count) {
      BoxStorage storage;
      const Float4 size{0.4f, 0.4f, 0.4f, 0.0f};
      for (int i = 0; i < count; ++i) {
        const auto center = Float4{static_cast<Float>(i) * 1.0f, 0.0f, 0.0f, 0.0f};
        storage.add(center - size, center + size);
      }
      return storage;
    }

    static bool rootIsNonEmptyLeaf(const KDTreeRoot &root) {
      return KDTreeRoot::isLeaf(root.rootLink) && !root.geometryOf(root.rootLink).empty();
    }

    // sums the geometry of all leaves reachable from the given link
    static ASizeT countLeafGeometry(const KDTreeRoot &root, const KDTreeLink link) {
      if (KDTreeRoot::isLeaf(link)) {
        return root.geometryOf(link).size();
      }
      const auto &children = root.childLinks[link];
      return countLeafGeometry(root, children.childA) + countLeafGeometry(root, children.childB);
    }

    // Writes an OFF mesh of long, thin, randomly oriented triangles in the unit cube.
    static void writeSliverMesh(const TempFile &file, const int count, const unsigned seed) {
      std::mt19937 random{seed};
      std::uniform_real_distribution<float> unit{0.f, 1.f};
      std::ofstream off{file.path};
      off << "OFF" << '\n' << 3 * count << ' ' << count << " 0" << '\n';
      for (int i = 0; i < count; ++i) {
        const float c[3] = {unit(random), unit(random), unit(random)};
        const float d[3] = {unit(random) - .5f, unit(random) - .5f, unit(random) - .5f};
        off << c[0] - d[0] << ' ' << c[1] - d[1] << ' ' << c[2] - d[2] << '\n';
        off << c[0] + d[0] << ' ' << c[1] + d[1] << ' ' << c[2] + d[2] << '\n';
        off << c[0] + d[0] + .01f << ' ' << c[1] + d[1] << ' ' << c[2] + d[2] + .01f << '\n';
      }
      for (int i = 0; i < count; ++i) {
        off << "3 " << 3 * i << ' ' << 3 * i + 1 << ' ' << 3 * i + 2 << '\n';
      }
    }

  public:
    TEST_METHOD(buildEmptyGeometryReturnsNull) {
      const auto balancer = MedianKDTreeBalancer{};
      const PGeometryNodeList empty{};
      auto root = balancer.build(empty);
      Assert::IsNull(root.get(), L"empty input must yield no tree", LINE_INFO());
    }

    TEST_METHOD(buildSinglePrimitiveProducesLeaf) {
      const auto balancer = MedianKDTreeBalancer{};
      BoxStorage storage;
      storage.add(Float4{-1.0f, -1.0f, -1.0f, 0.0f}, Float4{1.0f, 1.0f, 1.0f, 0.0f});

      auto root = balancer.build(storage.nodes);
      Assert::IsNotNull(root.get(), L"single-primitive tree should exist", LINE_INFO());
      Assert::IsTrue(rootIsNonEmptyLeaf(*root), L"single primitive should be a leaf", LINE_INFO());
      Assert::AreEqual(ASizeT{1}, root->geometryOf(root->rootLink).size(), L"leaf holds one node", LINE_INFO());
    }

    TEST_METHOD(buildBelowMaxNodesSizeStaysAsLeaf) {
      // 2 primitives is below the default maxNodesSize of 16, so the tree stops at the root leaf.
      const auto balancer = MedianKDTreeBalancer{};
      BoxStorage storage;
      storage.add(Float4{-2.0f, -1.0f, -1.0f, 0.0f}, Float4{-1.0f, 1.0f, 1.0f, 0.0f});
      storage.add(Float4{1.0f, -1.0f, -1.0f, 0.0f}, Float4{2.0f, 1.0f, 1.0f, 0.0f});

      auto root = balancer.build(storage.nodes);
      Assert::IsNotNull(root.get(), L"tree should exist", LINE_INFO());
      Assert::IsTrue(rootIsNonEmptyLeaf(*root), L"<=16 primitives stays as leaf", LINE_INFO());
      Assert::AreEqual(ASizeT{2}, root->geometryOf(root->rootLink).size(), L"leaf holds both boxes", LINE_INFO());
    }

    TEST_METHOD(buildAboveCostThresholdProducesSplit) {
      // 20 primitives can still terminate via the SAH cost post-check; 64 is large enough that the
      // split is cheaper than a fat leaf.
      const auto balancer = MedianKDTreeBalancer{};
      auto storage = manyBoxesAlongX(64);

      auto root = balancer.build(storage.nodes);
      Assert::IsNotNull(root.get(), L"tree should exist", LINE_INFO());
      Assert::IsTrue(!KDTreeRoot::isLeaf(root->rootLink), L"64 boxes should force a split", LINE_INFO());
    }

    TEST_METHOD(rootBoundingCoversAllPrimitives) {
      const auto balancer = MedianKDTreeBalancer{};
      auto storage = manyBoxesAlongX(64);

      auto root = balancer.build(storage.nodes);
      Assert::AreEqual(-0.4f, x(root->rootBounding.minimum), 0.001f, L"root min x", LINE_INFO());
      Assert::AreEqual(63.4f, x(root->rootBounding.maximum), 0.001f, L"root max x", LINE_INFO());
    }

    TEST_METHOD(splitMaintainsAllInputsViaLeaves) {
      // Each input box must end up in at least one leaf (may be duplicated when straddling a split).
      const auto balancer = MedianKDTreeBalancer{};
      auto storage = manyBoxesAlongX(32);

      auto root = balancer.build(storage.nodes);


      const auto totalLeafEntries = countLeafGeometry(*root, root->rootLink);
      Assert::IsTrue(totalLeafEntries >= ASizeT{32}, L"every input must reach at least one leaf", LINE_INFO());
    }

    TEST_METHOD(sahLeavesHoldAtMostMaxNodesSize) {
      // maxNodesSize (16) is the maximum leaf size: 64 separate boxes split down to leaves of at most 16, children
      // small enough to be leaves don't stop the split.
      const auto balancer = BruteForceSAHKDTreeBalancer{};
      auto storage = manyBoxesAlongX(64);

      auto root = balancer.build(storage.nodes);
      Assert::IsNotNull(root.get(), L"tree should exist", LINE_INFO());
      Assert::IsTrue(countLeafGeometry(*root, root->rootLink) >= ASizeT{64}, L"all boxes in leaves", LINE_INFO());
      for (const auto &leaf : root->leaves) {
        Assert::IsTrue(leaf.count <= 16u, L"no leaf above maxNodesSize", LINE_INFO());
      }
    }

    TEST_METHOD(samePositionPrimitivesTerminateAsLeaf) {
      const auto balancer = MedianKDTreeBalancer{};
      BoxStorage storage;
      // 20 coincident boxes — splitting cannot separate them. The balancer should still build a
      // valid tree without infinite recursion.
      for (int i = 0; i < 20; ++i) {
        storage.add(Float4{-0.5f, -0.5f, -0.5f, 0.0f}, Float4{0.5f, 0.5f, 0.5f, 0.0f});
      }

      auto root = balancer.build(storage.nodes);
      Assert::IsNotNull(root.get(), L"tree should still build", LINE_INFO());
      // The exact tree shape is balancer-specific; just ensure all 20 boxes are still represented.
      const auto totalLeafEntries = countLeafGeometry(*root, root->rootLink);
      Assert::IsTrue(totalLeafEntries >= ASizeT{20}, L"all coincident primitives represented", LINE_INFO());
    }

    TEST_METHOD(arithmeticMeanBalancerBuildsWorkingTree) {
      const auto balancer = ArithmeticMeanKDTreeBalancer{};
      auto storage = manyBoxesAlongX(64);

      auto root = balancer.build(storage.nodes);
      Assert::IsNotNull(root.get(), L"arithmetic mean balancer should build a tree", LINE_INFO());
      Assert::IsTrue(!KDTreeRoot::isLeaf(root->rootLink), L"64 boxes should split", LINE_INFO());
    }

    TEST_METHOD(maxAxisBalancerBuildsWorkingTree) {
      const auto balancer = MaxAxisKDTreeBalancer{};
      auto storage = manyBoxesAlongX(64);

      auto root = balancer.build(storage.nodes);
      Assert::IsNotNull(root.get(), L"max axis balancer should build a tree", LINE_INFO());
      Assert::IsTrue(!KDTreeRoot::isLeaf(root->rootLink), L"64 boxes should split", LINE_INFO());
    }

    TEST_METHOD(splitPlaneSelectionUsesMaxAxis) {
      // x-extent dominates by far, so a max-axis-style splitter should split on x and produce
      // children whose x-ranges meet at one point (no overlap on the chosen axis).
      const auto balancer = MedianKDTreeBalancer{};
      auto storage = manyBoxesAlongX(64);

      auto root = balancer.build(storage.nodes);
      Assert::IsTrue(!KDTreeRoot::isLeaf(root->rootLink), L"should split", LINE_INFO());

      const auto &children = root->childBoundings[root->rootLink];
      const auto leftMaxX = x(children.boundingA.maximum);
      const auto rightMinX = x(children.boundingB.minimum);
      Assert::IsTrue(leftMaxX <= rightMinX + 0.001f,
                     L"split should be along x with non-overlapping halves", LINE_INFO());
    }

    TEST_METHOD(buildResultsInDeeperTreeAsPrimitivesGrow) {
      const auto balancer = MedianKDTreeBalancer{};
      auto smallStorage = manyBoxesAlongX(64);
      auto largeStorage = manyBoxesAlongX(128);

      auto smallRoot = balancer.build(smallStorage.nodes);
      auto largeRoot = balancer.build(largeStorage.nodes);

      Assert::IsTrue(largeRoot->depth() >= smallRoot->depth(),
                     L"more primitives should yield depth at least as large", LINE_INFO());
    }

    TEST_METHOD(splittingPlaneOnSimpleBoundingProducesValidHalves) {
      // Direct test of KDTreeBounding::split — independent of balancer choice.
      const AxisAlignedBoundingBox parent{Float4{-1.0f, -1.0f, -1.0f, 0.0f}, Float4{1.0f, 1.0f, 1.0f, 0.0f}};
      const KDTreePlane splitter{0.5f, 0u};

      AxisAlignedBoundingBox leftBounding, rightBounding;
      KDTreeBounding::split(splitter, parent, leftBounding, rightBounding);

      Assert::AreEqual(-1.0f, x(leftBounding.minimum), 0.001f, L"left min x = parent min x", LINE_INFO());
      Assert::AreEqual(0.0f, x(leftBounding.maximum), 0.001f, L"left max x at midpoint", LINE_INFO());
      Assert::AreEqual(0.0f, x(rightBounding.minimum), 0.001f, L"right min x at midpoint", LINE_INFO());
      Assert::AreEqual(1.0f, x(rightBounding.maximum), 0.001f, L"right max x = parent max x", LINE_INFO());
      Assert::AreEqual(-1.0f, y(leftBounding.minimum), 0.001f, L"left min y preserved", LINE_INFO());
      Assert::AreEqual(1.0f, z(rightBounding.maximum), 0.001f, L"right max z preserved", LINE_INFO());
    }

    TEST_METHOD(splittingPlaneAtZeroIsLeftCollapsed) {
      // t=0 means split at min; left bounding collapses on the split axis.
      const AxisAlignedBoundingBox parent{Float4{-1.0f, -1.0f, -1.0f, 0.0f}, Float4{1.0f, 1.0f, 1.0f, 0.0f}};
      const KDTreePlane splitter{0.0f, 0u};

      AxisAlignedBoundingBox leftBounding, rightBounding;
      KDTreeBounding::split(splitter, parent, leftBounding, rightBounding);

      Assert::AreEqual(-1.0f, x(leftBounding.maximum), 0.001f, L"left collapses at min", LINE_INFO());
      Assert::AreEqual(-1.0f, x(rightBounding.minimum), 0.001f, L"right starts at min", LINE_INFO());
    }

    TEST_METHOD(findMinimumBoundingOfGeometryComputesUnion) {
      auto storage = manyBoxesAlongX(20);
      const auto bounding = KDTreeBounding::findMinimumBoundingOfGeometry(storage.nodes);
      // Each box has half-extent 0.4 around its center; the leftmost is centered at 0.0, so its min
      // x is -0.4. The rightmost is centered at 19.0, so its max x is 19.4.
      Assert::AreEqual(-0.4f, x(bounding.minimum), 0.001f, L"union min x", LINE_INFO());
      Assert::AreEqual(19.4f, x(bounding.maximum), 0.001f, L"union max x", LINE_INFO());
    }

    TEST_METHOD(findMinimumBoundingOfGeometrySinglePrimitive) {
      BoxStorage storage;
      storage.add(Float4{-2.0f, -3.0f, -4.0f, 0.0f}, Float4{2.0f, 3.0f, 4.0f, 0.0f});
      const auto bounding = KDTreeBounding::findMinimumBoundingOfGeometry(storage.nodes);
      Assert::AreEqual(-2.0f, x(bounding.minimum), 0.001f, L"min x", LINE_INFO());
      Assert::AreEqual(4.0f, z(bounding.maximum), 0.001f, L"max z", LINE_INFO());
    }

    TEST_METHOD(largeListProducesDeepTree) {
      const auto balancer = MedianKDTreeBalancer{};
      auto storage = manyBoxesAlongX(64);

      auto root = balancer.build(storage.nodes);
      Assert::IsNotNull(root.get(), L"tree should build", LINE_INFO());
      Assert::IsTrue(root->depth() >= ASizeT{2}, L"64 primitives should produce a multi-level tree",
                     LINE_INFO());
    }

    TEST_METHOD(maxAxisBalancerWithSinglePrimitive) {
      const auto balancer = MaxAxisKDTreeBalancer{};
      BoxStorage storage;
      storage.add(Float4{-1.0f, -1.0f, -1.0f, 0.0f}, Float4{1.0f, 1.0f, 1.0f, 0.0f});

      auto root = balancer.build(storage.nodes);
      Assert::IsNotNull(root.get(), L"single primitive tree should exist", LINE_INFO());
      Assert::IsTrue(rootIsNonEmptyLeaf(*root), L"single primitive is a leaf", LINE_INFO());
    }

    TEST_METHOD(threadsBuildTheSameTreeTogether) {
      // enough geometry for the parallel build, some of it straddling the splits
      std::mt19937 random{5};
      std::uniform_real_distribution<float> unit{0.f, 1.f};
      BoxStorage storage;
      for (int i = 0; i < 6000; ++i) {
        const auto cx = unit(random), cy = unit(random), cz = unit(random), size = 0.05f * unit(random);
        const auto center = Float4{cx, cy, cz, 0.0f};
        const auto halfSize = Float4{size, size, size, 0.0f};
        storage.add(center - halfSize, center + halfSize);
      }
      const auto balancer = BruteForceSAHKDTreeBalancer{};
      const auto together = balancer.build(storage.nodes);
      const auto threads = omp_get_max_threads();
      omp_set_num_threads(1);
      const auto alone = balancer.build(storage.nodes);
      omp_set_num_threads(threads);

      Assert::AreEqual(alone->nodeCount(), together->nodeCount(), L"as many nodes", LINE_INFO());
      Assert::IsTrue(alone->leafGeometry == together->leafGeometry, L"the same leaves", LINE_INFO());
      for (auto i = Zero<ASizeT>(); i < alone->childLinks.size(); ++i) {
        Assert::IsTrue(alone->childLinks[i].childA == together->childLinks[i].childA
                       && alone->childLinks[i].childB == together->childLinks[i].childB, L"the same links", LINE_INFO());
        const auto &expected = alone->childBoundings[i], &actual = together->childBoundings[i];
        Assert::IsTrue(allTrue3((expected.boundingA.minimum == actual.boundingA.minimum)
                                & (expected.boundingA.maximum == actual.boundingA.maximum)
                                & (expected.boundingB.minimum == actual.boundingB.minimum)
                                & (expected.boundingB.maximum == actual.boundingB.maximum)),
                       L"the same boxes", LINE_INFO());
      }
    }

    TEST_METHOD(sahSplitWithEmptySideGrowsNoEmptyLeaf) {
      // The SAH sweep counts the facets by their bounding boxes, the sort tests their exact overlap. Long slanted
      // facets cross the bounding of a deep node outside the node, so a sweep candidate can leave one side empty after
      // the sort (this seed and count do). The build continues with the other side instead of growing an empty child.
      TempFile file{".off"};
      writeSliverMesh(file, 2000, 1);
      const auto mesh = Mesh::loadFromOffFile(
          file.str(), false, std::make_unique<NaiveKDTreeTraverser<FacetIntersection>>(),
          std::make_unique<BruteForceSAHKDTreeBalancer>()
      );
      const auto *root = mesh->getGraph();
      Assert::IsNotNull(root, L"tree should exist", LINE_INFO());
      for (const auto &leaf : root->leaves) {
        Assert::IsTrue(leaf.count > 0u, L"no empty leaf", LINE_INFO());
      }
      Assert::IsTrue(countLeafGeometry(*root, root->rootLink) >= ASizeT{2000}, L"all facets in leaves", LINE_INFO());
    }
  };
}
