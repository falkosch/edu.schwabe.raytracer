#include "raytracing_tests.h"

#include "../../common/TempFile.h"

#include "raytracing/geometry/forms/meshes/Mesh.h"
#include "raytracing/geometry/partitioning/treebalancer/ArithmeticMeanKDTreeBalancer.h"
#include "raytracing/geometry/partitioning/treebalancer/BruteForceSAHKDTreeBalancer.h"
#include "raytracing/geometry/partitioning/treebalancer/MaxAxisKDTreeBalancer.h"
#include "raytracing/geometry/partitioning/treebalancer/MedianKDTreeBalancer.h"
#include "raytracing/geometry/partitioning/treebalancer/ObjectSAHKDTreeBalancer.h"
#include "raytracing/geometry/partitioning/treetraverser/NaiveKDTreeTraverser.h"

#include <algorithm>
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
      const Float4 size{zeroW(Float4(static_cast<Float>(0.4)))};
      for (int i = 0; i < count; ++i) {
        const auto center = Float4{static_cast<Float>(i) * One<Float>(), Zero<Float>(), Zero<Float>(), Zero<Float>()};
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

    // Random boxes in the unit cube, some large enough to straddle many splits
    static BoxStorage randomBoxes(const int count, const unsigned seed) {
      std::mt19937 random{seed};
      std::uniform_real_distribution<float> unit{0.f, 1.f};
      const auto next = [&] { return static_cast<Float>(unit(random)); };
      BoxStorage storage;
      for (int i = 0; i < count; ++i) {
        const auto cx = next(), cy = next(), cz = next(), size = static_cast<Float>(0.05) * next();
        const auto center = Float4{cx, cy, cz, Zero<Float>()};
        const auto halfSize = Float4{size, size, size, Zero<Float>()};
        storage.add(center - halfSize, center + halfSize);
      }
      return storage;
    }

    static bool sameBox(const AxisAlignedBoundingBox &a, const AxisAlignedBoundingBox &b) {
      return allTrue3((a.minimum == b.minimum) & (a.maximum == b.maximum));
    }

    static void assertSameTree(const KDTreeRoot &expected, const KDTreeRoot &actual) {
      Assert::AreEqual(expected.nodeCount(), actual.nodeCount(), L"as many nodes", LINE_INFO());
      Assert::IsTrue(expected.leafGeometry == actual.leafGeometry, L"the same leaves", LINE_INFO());
      Assert::IsTrue(sameBox(expected.rootBounding, actual.rootBounding), L"the same root box", LINE_INFO());
      for (auto i = Zero<ASizeT>(); i < expected.childLinks.size(); ++i) {
        Assert::IsTrue(expected.childLinks[i].childA == actual.childLinks[i].childA
                       && expected.childLinks[i].childB == actual.childLinks[i].childB, L"the same links", LINE_INFO());
        Assert::IsTrue(sameBox(expected.childBoundings[i].boundingA, actual.childBoundings[i].boundingA)
                       && sameBox(expected.childBoundings[i].boundingB, actual.childBoundings[i].boundingB),
                       L"the same boxes", LINE_INFO());
      }
    }

    // Each link's box is the smallest around the geometry below it
    static void assertTightBoxes(const KDTreeRoot &root) {
      const auto geometryBelow = [&root](const auto &self, const KDTreeLink link, PGeometryNodeList &geometry) -> void {
        if (KDTreeRoot::isLeaf(link)) {
          const auto leaf = root.geometryOf(link);
          geometry.insert(geometry.end(), leaf.begin(), leaf.end());
          return;
        }
        self(self, root.childLinks[link].childA, geometry);
        self(self, root.childLinks[link].childB, geometry);
      };
      const auto isTight = [&](const KDTreeLink link, const AxisAlignedBoundingBox &bounding) {
        PGeometryNodeList geometry;
        geometryBelow(geometryBelow, link, geometry);
        return sameBox(KDTreeBounding::findMinimumBoundingOfGeometry(geometry), bounding);
      };
      Assert::IsTrue(isTight(root.rootLink, root.rootBounding), L"the root's box", LINE_INFO());
      for (auto i = Zero<ASizeT>(); i < root.childLinks.size(); ++i) {
        Assert::IsTrue(isTight(root.childLinks[i].childA, root.childBoundings[i].boundingA)
                       && isTight(root.childLinks[i].childB, root.childBoundings[i].boundingB), L"a child's box",
                       LINE_INFO());
      }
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
      storage.add(zeroW(NegativeOne<Float4>()), zeroW(One<Float4>()));

      auto root = balancer.build(storage.nodes);
      Assert::IsNotNull(root.get(), L"single-primitive tree should exist", LINE_INFO());
      Assert::IsTrue(rootIsNonEmptyLeaf(*root), L"single primitive should be a leaf", LINE_INFO());
      Assert::AreEqual(ASizeT{1}, root->geometryOf(root->rootLink).size(), L"leaf holds one node", LINE_INFO());
    }

    TEST_METHOD(buildBelowMaxNodesSizeStaysAsLeaf) {
      // 2 primitives is below the default maxNodesSize of 16, so the tree stops at the root leaf.
      const auto balancer = MedianKDTreeBalancer{};
      BoxStorage storage;
      storage.add(
          Float4{NegativeTwo<Float>(), NegativeOne<Float>(), NegativeOne<Float>(), Zero<Float>()},
          Float4{NegativeOne<Float>(), One<Float>(), One<Float>(), Zero<Float>()}
      );
      storage.add(
          Float4{One<Float>(), NegativeOne<Float>(), NegativeOne<Float>(), Zero<Float>()},
          Float4{Two<Float>(), One<Float>(), One<Float>(), Zero<Float>()}
      );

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

    TEST_METHOD(theMedianSplitsAtTheMiddleElement) {
      // 65 boxes one apart along x: the plane lies at the start of the middle one, the 33rd, at 31.6 (by the element
      // after the middle one it lay at 32.6)
      const auto balancer = MedianKDTreeBalancer{};
      auto storage = manyBoxesAlongX(65);

      auto root = balancer.build(storage.nodes);
      Assert::IsTrue(!KDTreeRoot::isLeaf(root->rootLink), L"split", LINE_INFO());
      const auto &links = root->childLinks[root->rootLink];
      const auto &boxes = root->childBoundings[root->rootLink];
      const auto lowerIsA = x(boxes.boundingA.minimum) < x(boxes.boundingB.minimum);
      const auto &upper = lowerIsA ? boxes.boundingB : boxes.boundingA;
      Assert::AreEqual(
          static_cast<Float>(31.6), x(upper.minimum), static_cast<Float>(0.001), L"from the median on", LINE_INFO()
      );
      Assert::IsTrue(
          countLeafGeometry(*root, lowerIsA ? links.childB : links.childA) >= ASizeT{33}, L"the upper half",
          LINE_INFO()
      );
    }

    TEST_METHOD(rootBoundingCoversAllPrimitives) {
      const auto balancer = MedianKDTreeBalancer{};
      auto storage = manyBoxesAlongX(64);

      auto root = balancer.build(storage.nodes);
      Assert::AreEqual(
          static_cast<Float>(-0.4), x(root->rootBounding.minimum), static_cast<Float>(0.001), L"root min x", LINE_INFO()
      );
      Assert::AreEqual(
          static_cast<Float>(63.4), x(root->rootBounding.maximum), static_cast<Float>(0.001), L"root max x", LINE_INFO()
      );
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
        storage.add(zeroW(Float4(-Half<Float>())), zeroW(Half<Float4>()));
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
      Assert::IsTrue(leftMaxX <= rightMinX + static_cast<Float>(0.001),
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
      const AxisAlignedBoundingBox parent{zeroW(NegativeOne<Float4>()), zeroW(One<Float4>())};
      const KDTreePlane splitter{Half<Float>(), 0u};

      AxisAlignedBoundingBox leftBounding, rightBounding;
      KDTreeBounding::split(splitter, parent, leftBounding, rightBounding);

      Assert::AreEqual(
          NegativeOne<Float>(), x(leftBounding.minimum), static_cast<Float>(0.001), L"left min x = parent min x",
          LINE_INFO()
      );
      Assert::AreEqual(
          Zero<Float>(), x(leftBounding.maximum), static_cast<Float>(0.001), L"left max x at midpoint", LINE_INFO()
      );
      Assert::AreEqual(
          Zero<Float>(), x(rightBounding.minimum), static_cast<Float>(0.001), L"right min x at midpoint", LINE_INFO()
      );
      Assert::AreEqual(
          One<Float>(), x(rightBounding.maximum), static_cast<Float>(0.001), L"right max x = parent max x", LINE_INFO()
      );
      Assert::AreEqual(
          NegativeOne<Float>(), y(leftBounding.minimum), static_cast<Float>(0.001), L"left min y preserved", LINE_INFO()
      );
      Assert::AreEqual(
          One<Float>(), z(rightBounding.maximum), static_cast<Float>(0.001), L"right max z preserved", LINE_INFO()
      );
    }

    TEST_METHOD(splittingPlaneAtZeroIsLeftCollapsed) {
      // t=0 means split at min; left bounding collapses on the split axis.
      const AxisAlignedBoundingBox parent{zeroW(NegativeOne<Float4>()), zeroW(One<Float4>())};
      const KDTreePlane splitter{Zero<Float>(), 0u};

      AxisAlignedBoundingBox leftBounding, rightBounding;
      KDTreeBounding::split(splitter, parent, leftBounding, rightBounding);

      Assert::AreEqual(
          NegativeOne<Float>(), x(leftBounding.maximum), static_cast<Float>(0.001), L"left collapses at min",
          LINE_INFO()
      );
      Assert::AreEqual(
          NegativeOne<Float>(), x(rightBounding.minimum), static_cast<Float>(0.001), L"right starts at min", LINE_INFO()
      );
    }

    TEST_METHOD(findMinimumBoundingOfGeometryComputesUnion) {
      auto storage = manyBoxesAlongX(20);
      const auto bounding = KDTreeBounding::findMinimumBoundingOfGeometry(storage.nodes);
      // Each box has half-extent 0.4 around its center; the leftmost is centered at 0.0, so its min
      // x is -0.4. The rightmost is centered at 19.0, so its max x is 19.4.
      Assert::AreEqual(
          static_cast<Float>(-0.4), x(bounding.minimum), static_cast<Float>(0.001), L"union min x", LINE_INFO()
      );
      Assert::AreEqual(
          static_cast<Float>(19.4), x(bounding.maximum), static_cast<Float>(0.001), L"union max x", LINE_INFO()
      );
    }

    TEST_METHOD(findMinimumBoundingOfGeometrySinglePrimitive) {
      BoxStorage storage;
      storage.add(
          Float4{NegativeTwo<Float>(), static_cast<Float>(-3), static_cast<Float>(-4), Zero<Float>()},
          Float4{Two<Float>(), static_cast<Float>(3), static_cast<Float>(4), Zero<Float>()}
      );
      const auto bounding = KDTreeBounding::findMinimumBoundingOfGeometry(storage.nodes);
      Assert::AreEqual(NegativeTwo<Float>(), x(bounding.minimum), static_cast<Float>(0.001), L"min x", LINE_INFO());
      Assert::AreEqual(static_cast<Float>(4), z(bounding.maximum), static_cast<Float>(0.001), L"max z", LINE_INFO());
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
      storage.add(zeroW(NegativeOne<Float4>()), zeroW(One<Float4>()));

      auto root = balancer.build(storage.nodes);
      Assert::IsNotNull(root.get(), L"single primitive tree should exist", LINE_INFO());
      Assert::IsTrue(rootIsNonEmptyLeaf(*root), L"single primitive is a leaf", LINE_INFO());
    }

    TEST_METHOD(threadsBuildTheSameTreeTogether) {
      // enough geometry for the parallel build, some of it straddling the splits
      const auto storage = randomBoxes(6000, 5);
      const auto splitsSpace = BruteForceSAHKDTreeBalancer{};
      const auto splitsObjects = ObjectSAHKDTreeBalancer{};
      for (const KDTreeBalancer *balancer : {static_cast<const KDTreeBalancer *>(&splitsSpace),
                                             static_cast<const KDTreeBalancer *>(&splitsObjects)}) {
        const auto together = balancer->build(storage.nodes);
        const auto threads = omp_get_max_threads();
        omp_set_num_threads(1);
        const auto alone = balancer->build(storage.nodes);
        omp_set_num_threads(threads);
        assertSameTree(*alone, *together);
      }
    }

    TEST_METHOD(objectSAHHoldsEachNodeInOneLeaf) {
      const auto storage = randomBoxes(3000, 9);
      const auto root = ObjectSAHKDTreeBalancer{}.build(storage.nodes);
      auto expected = storage.nodes, actual = root->leafGeometry;
      std::ranges::sort(expected);
      std::ranges::sort(actual);
      Assert::IsTrue(expected == actual, L"each box once", LINE_INFO());
      for (const auto &leaf : root->leaves) {
        Assert::IsTrue(leaf.count > 0u && leaf.count <= 16u, L"neither empty nor above maxNodesSize", LINE_INFO());
      }
      Assert::IsTrue(root->depth() <= KDTreeRoot::MaxDepth, L"fits the traversal stacks", LINE_INFO());
      assertTightBoxes(*root);
    }

    TEST_METHOD(objectSAHSplitsFlatGeometry) {
      // boxes without a volume in a plane across an axis, as a flat mesh's facets
      BoxStorage storage;
      for (int i = 0; i < 400; ++i) {
        const auto corner =
            Float4{static_cast<Float>(i % 20), Zero<Float>(), static_cast<Float>(i / 20), Zero<Float>()};
        storage.add(corner, corner + Float4{One<Float>(), Zero<Float>(), One<Float>(), Zero<Float>()});
      }
      const auto root = ObjectSAHKDTreeBalancer{}.build(storage.nodes);
      for (const auto &leaf : root->leaves) {
        Assert::IsTrue(leaf.count <= 16u, L"no leaf above maxNodesSize", LINE_INFO());
      }
      Assert::AreEqual(storage.nodes.size(), root->leafGeometry.size(), L"each box once", LINE_INFO());
    }

    TEST_METHOD(objectSAHKeepsCoincidentGeometry) {
      BoxStorage storage;
      for (int i = 0; i < 2000; ++i) {
        storage.add(zeroW(Float4(-Half<Float>())), zeroW(Half<Float4>()));
      }
      const auto root = ObjectSAHKDTreeBalancer{}.build(storage.nodes);
      Assert::AreEqual(storage.nodes.size(), root->leafGeometry.size(), L"each box once", LINE_INFO());
      Assert::IsTrue(root->depth() <= KDTreeRoot::MaxDepth, L"fits the traversal stacks", LINE_INFO());
    }

    TEST_METHOD(refitFollowsTheGeometry) {
      // enough geometry for the parallel refit
      std::vector<std::unique_ptr<SceneObject>> objects;
      PGeometryNodeList nodes;
      std::mt19937 random{13};
      std::uniform_real_distribution<float> unit{0.f, 1.f};
      const auto next = [&] { return static_cast<Float>(unit(random)); };
      const auto vector = [&] {
        const auto vx = next(), vy = next(), vz = next();
        return Float3{vx, vy, vz};
      };
      for (int i = 0; i < 5000; ++i) {
        objects.push_back(std::make_unique<SceneObject>("box " + std::to_string(i)));
        objects.back()->setForm(std::make_unique<Box>());
        objects.back()->scale(vector() * Float3(static_cast<Float>(0.05)));
        objects.back()->translate(vector());
        nodes.push_back(objects.back().get());
      }
      const auto parameters = KDTreeBalancer::buildParameters(nodes.size());
      const auto root = ObjectSAHKDTreeBalancer{}.build(nodes);
      const auto fresh = ObjectSAHKDTreeBalancer{}.build(nodes);
      const auto cost = root->cost(parameters);

      root->refit();
      assertSameTree(*fresh, *root);
      Assert::AreEqual(cost, root->cost(parameters), L"as expensive", LINE_INFO());

      for (const auto &object : objects) {
        object->translate(vector());
      }
      root->refit();
      Assert::IsTrue(fresh->leafGeometry == root->leafGeometry, L"the same leaves", LINE_INFO());
      assertTightBoxes(*root);
      Assert::IsTrue(root->cost(parameters) > OneHalf<Float>() * cost, L"torn up: more expensive", LINE_INFO());

      const auto threads = omp_get_max_threads();
      const auto together = root->cost(parameters);
      omp_set_num_threads(1);
      const auto alone = root->cost(parameters);
      omp_set_num_threads(threads);
      Assert::AreEqual(alone, together, L"the same for any number of threads", LINE_INFO());
    }

    TEST_METHOD(costSumsTheNodesBySurfaceArea) {
      // a single leaf: its cost by its box's area
      auto storage = manyBoxesAlongX(2);
      const auto parameters = KDTreeBalancer::buildParameters(storage.nodes.size());
      const auto leaf = ObjectSAHKDTreeBalancer{}.build(storage.nodes);
      const auto leafCost = y(parameters.costParameters)
        * (One<Float>() + Two<Float>() * storage.nodes[0]->getIndividualIntersectionCosts());
      const auto area = static_cast<Float>(2.0 * (1.8 * 0.8 + 1.8 * 0.8 + 0.8 * 0.8));
      Assert::AreEqual(
          One<Float>(), leaf->cost(parameters) / (surfaceArea(leaf->rootBounding) * leafCost), static_cast<Float>(1e-5),
          L"a leaf's cost", LINE_INFO()
      );
      Assert::AreEqual(area, surfaceArea(leaf->rootBounding), static_cast<Float>(1e-4), L"its area", LINE_INFO());

      // with inner nodes: each box's area times its cost
      storage = manyBoxesAlongX(64);
      const auto root = ObjectSAHKDTreeBalancer{}.build(storage.nodes);
      const auto costOf = [&](const KDTreeLink link, const AxisAlignedBoundingBox &bounding) {
        const auto costs = KDTreeRoot::isLeaf(link)
          ? y(parameters.costParameters) * (One<Float>() + static_cast<Float>(root->geometryOf(link).size())
                                            * storage.nodes[0]->getIndividualIntersectionCosts())
          : x(parameters.costParameters);
        return surfaceArea(bounding) * costs;
      };
      auto expected = costOf(root->rootLink, root->rootBounding);
      for (auto i = Zero<ASizeT>(); i < root->childLinks.size(); ++i) {
        expected += costOf(root->childLinks[i].childA, root->childBoundings[i].boundingA)
          + costOf(root->childLinks[i].childB, root->childBoundings[i].boundingB);
      }
      Assert::IsTrue(root->childLinks.size() > ASizeT{2}, L"inner nodes", LINE_INFO());
      Assert::AreEqual(
          One<Float>(), root->cost(parameters) / expected, static_cast<Float>(1e-5), L"the tree's cost", LINE_INFO()
      );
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
