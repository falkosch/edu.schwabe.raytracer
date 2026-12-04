#include "raytracing_tests.h"

#include <raytracing/common/float_array.h>

#include "BoxNodesTraverser.h"
#include "CountingBoxNodesTraverser.h"

#include "raytracing/geometry/partitioning/treebalancer/BruteForceSAHKDTreeBalancer.h"
#include "raytracing/geometry/partitioning/treebalancer/MedianKDTreeBalancer.h"
#include "raytracing/geometry/partitioning/treetraverser/NaiveKDTreeTraverser.h"
#include "raytracing/geometry/partitioning/treetraverser/VoxelizationKDTreeTraverser.h"
#include "raytracing/geometry/partitioning/treetraverser/WideKDTreeTraverser.h"

#include <array>
#include <bit>
#include <random>

namespace raytracer::test {
  TEST_CLASS(TraverserTest) {
    struct BoxTreeFixture {
      std::vector<std::unique_ptr<Box>> ownedBoxes;
      PGeometryNodeList nodes;
      std::unique_ptr<KDTreeRoot> root;
      BoxNodesTraverser nodesTraverser;
    };

    static BoxTreeFixture makeThreeBoxesOnXAxis() {
      BoxTreeFixture fix;
      // three boxes spaced along x at -3, 0, 3
      const Float4 size{zeroW(Half<Float4>())};
      for (Float cx : floatArray({-3, 0, 3})) {
        const auto center = Float4{cx, Zero<Float>(), Zero<Float>(), Zero<Float>()};
        auto box = std::make_unique<Box>(center - size, center + size);
        fix.nodes.push_back(box.get());
        fix.ownedBoxes.push_back(std::move(box));
      }
      const MedianKDTreeBalancer balancer{};
      fix.root = balancer.build(fix.nodes);
      return fix;
    }

    static KDTreeLink addEmptyLeaf(KDTreeRoot &root) {
      root.leaves.push_back(KDTreeLeaf{Zero<std::uint32_t>(), Zero<std::uint32_t>()});
      return static_cast<KDTreeLink>(root.leaves.size() - One<ASizeT>()) | KDTreeRoot::LeafFlag;
    }

    // Inner node at the given depth (1 for the root) in blocks of KDTreeWideNode::Levels complete levels. Below a
    // block, the leftmost child continues with the next block and the others are empty leaves; nodes at
    // KDTreeRoot::MaxDepth are leaves. All boxes are the same.
    static KDTreeLink addBlockChain(KDTreeRoot &root, const AxisAlignedBoundingBox &box, const ASizeT depth,
                                    const bool leftmost) {
      const auto inner = root.childLinks.size();
      root.childBoundings.push_back(KDTreeChildBoundings{box, box});
      root.childLinks.emplace_back();
      const auto blockEnd = depth % KDTreeWideNode::Levels == Zero<ASizeT>();
      const auto child = [&](const bool childLeftmost) {
        if (depth + One<ASizeT>() >= KDTreeRoot::MaxDepth || (blockEnd && !childLeftmost)) {
          return addEmptyLeaf(root);
        }
        return addBlockChain(root, box, depth + One<ASizeT>(), childLeftmost || blockEnd);
      };
      const auto childA = child(leftmost);
      const auto childB = child(false);
      root.childLinks[inner] = KDTreeChildLinks{childA, childB};
      return static_cast<KDTreeLink>(inner);
    }

  public:
    TEST_METHOD(naiveTraverserNearestHitsClosestBox) {
      auto fix = makeThreeBoxesOnXAxis();
      const NaiveKDTreeTraverser<FacetIntersection> traverser{};
      // ray along +x from x=-10; first hit is the leftmost box at x=-3.5, distance 6.5
      const Ray ray{Float4{static_cast<Float>(-10), Zero<Float>(), Zero<Float>(), Zero<Float>()}, OneX<Float4>()};
      const RayCast rayCast{ray, Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(100)};
      FacetIntersection intersection{};

      const auto distance = traverser.findNearestIntersection(fix.nodesTraverser, *fix.root, rayCast, nullptr, intersection);

      Assert::AreEqual(
          static_cast<Float>(6.5), distance, static_cast<Float>(0.001), L"closest box hit at x=-3.5", LINE_INFO()
      );
    }

    TEST_METHOD(naiveTraverserNearestPicksNearestNotFirst) {
      auto fix = makeThreeBoxesOnXAxis();
      const NaiveKDTreeTraverser<FacetIntersection> traverser{};
      // ray from +x going toward -x; nearest hit must be rightmost box first, not leftmost
      const Ray ray{
          Float4{static_cast<Float>(10), Zero<Float>(), Zero<Float>(), Zero<Float>()},
          Float4{NegativeOne<Float>(), Zero<Float>(), Zero<Float>(), Zero<Float>()}
      };
      const RayCast rayCast{ray, Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(100)};
      FacetIntersection intersection{};

      const auto distance = traverser.findNearestIntersection(fix.nodesTraverser, *fix.root, rayCast, nullptr, intersection);

      Assert::AreEqual(
          static_cast<Float>(6.5), distance, static_cast<Float>(0.001), L"rightmost box hit first at x=3.5", LINE_INFO()
      );
    }

    TEST_METHOD(naiveTraverserNearestMissReturnsMaxDistance) {
      auto fix = makeThreeBoxesOnXAxis();
      const NaiveKDTreeTraverser<FacetIntersection> traverser{};
      // ray that passes above every box
      const Ray ray{
          Float4{static_cast<Float>(-10), static_cast<Float>(5), Zero<Float>(), Zero<Float>()}, OneX<Float4>()
      };
      const RayCast rayCast{ray, Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(100)};
      FacetIntersection intersection{};

      const auto distance = traverser.findNearestIntersection(fix.nodesTraverser, *fix.root, rayCast, nullptr, intersection);

      Assert::AreEqual(static_cast<Float>(100), distance, L"miss returns maxDistance", LINE_INFO());
    }

    TEST_METHOD(naiveTraverserMissesEntireTreeBoundsEarly) {
      auto fix = makeThreeBoxesOnXAxis();
      const NaiveKDTreeTraverser<FacetIntersection> traverser{};
      // ray that never enters root bounding (root spans x ∈ [-3.5, 3.5], y ∈ [-0.5, 0.5])
      const Ray ray{Float4{Zero<Float>(), static_cast<Float>(100), Zero<Float>(), Zero<Float>()}, OneY<Float4>()};
      const RayCast rayCast{ray, Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(50)};
      FacetIntersection intersection{};

      const auto distance = traverser.findNearestIntersection(fix.nodesTraverser, *fix.root, rayCast, nullptr, intersection);

      Assert::AreEqual(
          static_cast<Float>(50), distance, L"ray pointing away from tree bounds returns maxDistance", LINE_INFO()
      );
    }

    TEST_METHOD(naiveTraverserRayStartingInsideTreeBoundsHits) {
      auto fix = makeThreeBoxesOnXAxis();
      const NaiveKDTreeTraverser<FacetIntersection> traverser{};
      // origin between the leftmost and middle box; nearest hit goes forward into middle box
      const Ray ray{Float4{-OneHalf<Float>(), Zero<Float>(), Zero<Float>(), Zero<Float>()}, OneX<Float4>()};
      const RayCast rayCast{ray, Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(100)};
      FacetIntersection intersection{};

      const auto distance = traverser.findNearestIntersection(fix.nodesTraverser, *fix.root, rayCast, nullptr, intersection);

      // middle box at x ∈ [-0.5, 0.5]; from x=-1.5 the entry is at x=-0.5, distance 1.0
      Assert::AreEqual(
          One<Float>(), distance, static_cast<Float>(0.001), L"interior origin hits next box at distance 1", LINE_INFO()
      );
    }

    TEST_METHOD(naiveTraverserMaxDistancePrunes) {
      auto fix = makeThreeBoxesOnXAxis();
      const NaiveKDTreeTraverser<FacetIntersection> traverser{};
      // ray that would hit at distance 6.5 but maxDistance=2 forbids it
      const Ray ray{Float4{static_cast<Float>(-10), Zero<Float>(), Zero<Float>(), Zero<Float>()}, OneX<Float4>()};
      const RayCast rayCast{ray, Zero<Float4::VectorBoolType>(), Size2(0, 0), Two<Float>()};
      FacetIntersection intersection{};

      const auto distance = traverser.findNearestIntersection(fix.nodesTraverser, *fix.root, rayCast, nullptr, intersection);

      Assert::AreEqual(Two<Float>(), distance, L"hit at 6.5 beyond maxDistance=2 returns maxDistance", LINE_INFO());
    }

    TEST_METHOD(naiveTraverserMaxDistanceJustWithinReturnsHit) {
      auto fix = makeThreeBoxesOnXAxis();
      const NaiveKDTreeTraverser<FacetIntersection> traverser{};
      const Ray ray{Float4{static_cast<Float>(-10), Zero<Float>(), Zero<Float>(), Zero<Float>()}, OneX<Float4>()};
      const RayCast rayCast{ray, Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(6.501)};
      FacetIntersection intersection{};

      const auto distance = traverser.findNearestIntersection(fix.nodesTraverser, *fix.root, rayCast, nullptr, intersection);

      Assert::AreEqual(
          static_cast<Float>(6.5), distance, static_cast<Float>(0.001), L"hit just within maxDistance", LINE_INFO()
      );
    }

    TEST_METHOD(naiveTraverserAnyHitFinds) {
      auto fix = makeThreeBoxesOnXAxis();
      const NaiveKDTreeTraverser<FacetIntersection> traverser{};
      const Ray ray{Float4{static_cast<Float>(-10), Zero<Float>(), Zero<Float>(), Zero<Float>()}, OneX<Float4>()};
      const RayCast rayCast{ray, Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(100)};
      FacetIntersection intersection{};

      const auto distance = traverser.findAnyIntersection(fix.nodesTraverser, *fix.root, rayCast, nullptr, intersection);

      Assert::IsTrue(distance < static_cast<Float>(100), L"findAny should find a hit", LINE_INFO());
      Assert::IsTrue(distance >= static_cast<Float>(6.499), L"hit no closer than nearest", LINE_INFO());
    }

    TEST_METHOD(naiveTraverserAnyHitMisses) {
      auto fix = makeThreeBoxesOnXAxis();
      const NaiveKDTreeTraverser<FacetIntersection> traverser{};
      const Ray ray{
          Float4{static_cast<Float>(-10), static_cast<Float>(5), Zero<Float>(), Zero<Float>()}, OneX<Float4>()
      };
      const RayCast rayCast{ray, Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(100)};
      FacetIntersection intersection{};

      const auto distance = traverser.findAnyIntersection(fix.nodesTraverser, *fix.root, rayCast, nullptr, intersection);

      Assert::AreEqual(static_cast<Float>(100), distance, L"findAny miss returns maxDistance", LINE_INFO());
    }

    TEST_METHOD(naiveTraverserAnyHitMaxDistanceExcludesHit) {
      auto fix = makeThreeBoxesOnXAxis();
      const NaiveKDTreeTraverser<FacetIntersection> traverser{};
      const Ray ray{Float4{static_cast<Float>(-10), Zero<Float>(), Zero<Float>(), Zero<Float>()}, OneX<Float4>()};
      const RayCast rayCast{ray, Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(5)};
      FacetIntersection intersection{};

      const auto distance = traverser.findAnyIntersection(fix.nodesTraverser, *fix.root, rayCast, nullptr, intersection);

      Assert::AreEqual(static_cast<Float>(5), distance, L"any hit at 6.5 with maxDistance=5 returns 5", LINE_INFO());
    }

    TEST_METHOD(naiveTraverserDiagonalRayHits) {
      auto fix = makeThreeBoxesOnXAxis();
      const NaiveKDTreeTraverser<FacetIntersection> traverser{};
      // diagonal toward middle box
      const auto dir = normalize3(OneX<Float4>());
      const Ray ray{Float4{static_cast<Float>(-10), Zero<Float>(), Zero<Float>(), Zero<Float>()}, dir};
      const RayCast rayCast{ray, Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(100)};
      FacetIntersection intersection{};

      const auto distance = traverser.findNearestIntersection(fix.nodesTraverser, *fix.root, rayCast, nullptr, intersection);

      Assert::IsTrue(distance < static_cast<Float>(100), L"axial ray should hit a box", LINE_INFO());
      Assert::IsTrue(distance > Zero<Float>(), L"hit must be in front of origin", LINE_INFO());
    }

    TEST_METHOD(naiveTraverserSelfOcclusionSkipsLastHit) {
      auto fix = makeThreeBoxesOnXAxis();
      const NaiveKDTreeTraverser<FacetIntersection> traverser{};
      const Ray ray{Float4{static_cast<Float>(-10), Zero<Float>(), Zero<Float>(), Zero<Float>()}, OneX<Float4>()};
      const RayCast rayCast{ray, Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(100)};
      FacetIntersection priorHit{};

      const auto firstDistance = traverser.findNearestIntersection(fix.nodesTraverser, *fix.root, rayCast, nullptr, priorHit);
      Assert::AreEqual(
          static_cast<Float>(6.5), firstDistance, static_cast<Float>(0.001), L"first hit at leftmost box", LINE_INFO()
      );
      Assert::IsNotNull(priorHit.node, L"first cast should populate node pointer", LINE_INFO());

      FacetIntersection followUp{};
      const auto distance = traverser.findNearestIntersection(fix.nodesTraverser, *fix.root, rayCast, &priorHit, followUp);

      // skipping the leftmost box, the next nearest hit is the middle box at x=-0.5, distance 9.5
      Assert::AreEqual(
          static_cast<Float>(9.5), distance, static_cast<Float>(0.001), L"self-occlusion advances to next box",
          LINE_INFO()
      );
    }

    TEST_METHOD(naiveTraverserHitFromBehindCube) {
      auto fix = makeThreeBoxesOnXAxis();
      const NaiveKDTreeTraverser<FacetIntersection> traverser{};
      const Ray ray{
          Float4{static_cast<Float>(10), Zero<Float>(), Zero<Float>(), Zero<Float>()},
          Float4{NegativeOne<Float>(), Zero<Float>(), Zero<Float>(), Zero<Float>()}
      };
      const RayCast rayCast{ray, Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(100)};
      FacetIntersection intersection{};

      const auto distance = traverser.findNearestIntersection(fix.nodesTraverser, *fix.root, rayCast, nullptr, intersection);

      Assert::AreEqual(
          static_cast<Float>(6.5), distance, static_cast<Float>(0.001), L"hit rightmost box from behind", LINE_INFO()
      );
    }

    TEST_METHOD(naiveTraverserSetsIntersectionVertex) {
      auto fix = makeThreeBoxesOnXAxis();
      const NaiveKDTreeTraverser<FacetIntersection> traverser{};
      const Ray ray{Float4{static_cast<Float>(-10), Zero<Float>(), Zero<Float>(), Zero<Float>()}, OneX<Float4>()};
      const RayCast rayCast{ray, Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(100)};
      FacetIntersection intersection{};

      const auto distance =
          traverser.findNearestIntersection(fix.nodesTraverser, *fix.root, rayCast, nullptr, intersection);

      Assert::AreEqual(static_cast<Float>(6.5), distance, static_cast<Float>(0.001), L"distance", LINE_INFO());
      Assert::AreEqual(
          static_cast<Float>(-3.5), x(intersection.vertex), static_cast<Float>(0.001), L"hit point x", LINE_INFO()
      );
      Assert::IsNotNull(intersection.node, L"node pointer set", LINE_INFO());
    }

    TEST_METHOD(naiveTraverserManyBoxesAcrossSplitsAllReachable) {
      // 32 boxes laid out on x-axis; verify every box can be hit individually.
      BoxTreeFixture fix;
      const Float4 size{zeroW(Float4(static_cast<Float>(0.4)))};
      for (int i = 0; i < 32; ++i) {
        const auto center = Float4{static_cast<Float>(i) * One<Float>(), Zero<Float>(), Zero<Float>(), Zero<Float>()};
        auto box = std::make_unique<Box>(center - size, center + size);
        fix.nodes.push_back(box.get());
        fix.ownedBoxes.push_back(std::move(box));
      }
      const MedianKDTreeBalancer balancer{};
      fix.root = balancer.build(fix.nodes);

      const NaiveKDTreeTraverser<FacetIntersection> traverser{};

      for (int i = 0; i < 32; ++i) {
        const auto cx = static_cast<Float>(i);
        const Ray ray{Float4{cx, static_cast<Float>(-5), Zero<Float>(), Zero<Float>()}, OneY<Float4>()};
        const RayCast rayCast{ray, Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(100)};
        FacetIntersection intersection{};

        const auto distance = traverser.findNearestIntersection(fix.nodesTraverser, *fix.root, rayCast, nullptr, intersection);

        Assert::AreEqual(
            static_cast<Float>(4.6), distance, static_cast<Float>(0.001),
            L"each box should be reachable through traversal", LINE_INFO()
        );
      }
    }

    static BoxTreeFixture makeBoxesAlongX(const int count) {
      BoxTreeFixture fix;
      const Float4 size{zeroW(Float4(static_cast<Float>(0.4)))};
      for (int i = 0; i < count; ++i) {
        const auto center = Float4{static_cast<Float>(i) * One<Float>(), Zero<Float>(), Zero<Float>(), Zero<Float>()};
        auto box = std::make_unique<Box>(center - size, center + size);
        fix.nodes.push_back(box.get());
        fix.ownedBoxes.push_back(std::move(box));
      }
      const MedianKDTreeBalancer balancer{};
      fix.root = balancer.build(fix.nodes);
      return fix;
    }

    TEST_METHOD(naiveTraverserRayThroughBothChildrenFindsNearest) {
      // A ray along x crosses every split, so the traversal defers child B at each inner node and has to resume it.
      auto fix = makeBoxesAlongX(64);
      Assert::IsFalse(KDTreeRoot::isLeaf(fix.root->rootLink), L"64 boxes should split", LINE_INFO());
      const NaiveKDTreeTraverser<FacetIntersection> traverser{};
      FacetIntersection intersection{};

      const Ray fromLeft{Float4{static_cast<Float>(-10), Zero<Float>(), Zero<Float>(), Zero<Float>()}, OneX<Float4>()};
      const RayCast leftCast{fromLeft, Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(100)};
      auto distance = traverser.findNearestIntersection(fix.nodesTraverser, *fix.root, leftCast, nullptr, intersection);
      Assert::AreEqual(
          static_cast<Float>(9.6), distance, static_cast<Float>(0.001), L"first box from the left, at x=-0.4",
          LINE_INFO()
      );
      Assert::IsTrue(intersection.node == fix.nodes.front(), L"hit node is the leftmost box", LINE_INFO());

      const Ray fromRight{
          Float4{static_cast<Float>(70), Zero<Float>(), Zero<Float>(), Zero<Float>()},
          Float4{NegativeOne<Float>(), Zero<Float>(), Zero<Float>(), Zero<Float>()}
      };
      const RayCast rightCast{fromRight, Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(100)};
      distance = traverser.findNearestIntersection(fix.nodesTraverser, *fix.root, rightCast, nullptr, intersection);
      Assert::AreEqual(
          static_cast<Float>(6.6), distance, static_cast<Float>(0.001), L"first box from the right, at x=63.4",
          LINE_INFO()
      );
      Assert::IsTrue(intersection.node == fix.nodes.back(), L"hit node is the rightmost box", LINE_INFO());

      const RayCast shortCast{fromLeft, Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(9)};
      distance = traverser.findNearestIntersection(fix.nodesTraverser, *fix.root, shortCast, nullptr, intersection);
      Assert::AreEqual(static_cast<Float>(9), distance, L"maxDistance ends before the first box", LINE_INFO());
    }

    TEST_METHOD(naiveTraverserSkipsSubtreeWhenBothChildBoxesAreMissed) {
      // Two clusters of small boxes (22 and 20), 20 units apart on x. The median of the 42 box minima falls into the
      // gap, so the median balancer splits the root there and each child box shrinks to its cluster. A ray crossing
      // the root box between the clusters misses both child boxes and must not reach any leaf.
      BoxTreeFixture fix;
      const Float4 size{zeroW(Float4(static_cast<Float>(0.02)))};
      for (const auto &[offset, count] : {std::pair{Zero<Float>(), 22}, std::pair{static_cast<Float>(20), 20}}) {
        for (int i = 0; i < count; ++i) {
          const auto center = Float4{
              offset + static_cast<Float>(i) * static_cast<Float>(0.05), Zero<Float>(), Zero<Float>(), Zero<Float>()
          };
          auto box = std::make_unique<Box>(center - size, center + size);
          fix.nodes.push_back(box.get());
          fix.ownedBoxes.push_back(std::move(box));
        }
      }
      const MedianKDTreeBalancer balancer{};
      fix.root = balancer.build(fix.nodes);
      Assert::IsFalse(KDTreeRoot::isLeaf(fix.root->rootLink), L"42 boxes in two clusters should split", LINE_INFO());
      const auto &rootChildren = fix.root->childBoundings[fix.root->rootLink];
      Assert::IsTrue(
          x(rootChildren.boundingA.maximum) < static_cast<Float>(10), L"child A shrinks to the left cluster",
          LINE_INFO()
      );
      Assert::IsTrue(
          x(rootChildren.boundingB.minimum) > static_cast<Float>(10), L"child B shrinks to the right cluster",
          LINE_INFO()
      );

      const NaiveKDTreeTraverser<FacetIntersection> traverser{};
      const CountingBoxNodesTraverser counting{};
      const Ray betweenClusters{
          Float4{static_cast<Float>(10), static_cast<Float>(-5), Zero<Float>(), Zero<Float>()}, OneY<Float4>()
      };
      const RayCast rayCast{betweenClusters, Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(100)};
      Assert::IsTrue(overlaps(rayCast, fix.root->rootBounding), L"the ray crosses the root box", LINE_INFO());
      FacetIntersection intersection{};

      auto distance = traverser.findNearestIntersection(counting, *fix.root, rayCast, nullptr, intersection);
      Assert::AreEqual(static_cast<Float>(100), distance, L"nearest: nothing between the clusters", LINE_INFO());
      Assert::AreEqual(0, counting.leafCalls, L"nearest: no leaf reached", LINE_INFO());

      distance = traverser.findAnyIntersection(counting, *fix.root, rayCast, nullptr, intersection);
      Assert::AreEqual(static_cast<Float>(100), distance, L"any: nothing between the clusters", LINE_INFO());
      Assert::AreEqual(0, counting.leafCalls, L"any: no leaf reached", LINE_INFO());
    }

    TEST_METHOD(naiveTraverserNearestEntersNearerChildFirst) {
      // The two clusters of naiveTraverserSkipsSubtreeWhenBothChildBoxesAreMissed, each an inner node with two leaves.
      // A ray from +x along the boxes enters child B first. Taking B first, its hit shortens the ray, and A's leaf
      // boxes then lie beyond it: only B's two leaves are called. Taking A first would also call A's two leaves.
      BoxTreeFixture fix;
      const Float4 size{zeroW(Float4(static_cast<Float>(0.02)))};
      for (const auto &[offset, count] : {std::pair{Zero<Float>(), 22}, std::pair{static_cast<Float>(20), 20}}) {
        for (int i = 0; i < count; ++i) {
          const auto center = Float4{
              offset + static_cast<Float>(i) * static_cast<Float>(0.05), Zero<Float>(), Zero<Float>(), Zero<Float>()
          };
          auto box = std::make_unique<Box>(center - size, center + size);
          fix.nodes.push_back(box.get());
          fix.ownedBoxes.push_back(std::move(box));
        }
      }
      const MedianKDTreeBalancer balancer{};
      fix.root = balancer.build(fix.nodes);
      Assert::IsFalse(KDTreeRoot::isLeaf(fix.root->rootLink), L"42 boxes in two clusters should split", LINE_INFO());
      const auto &rootChildren = fix.root->childLinks[fix.root->rootLink];
      Assert::IsFalse(KDTreeRoot::isLeaf(rootChildren.childA), L"child A (22 boxes) is inner", LINE_INFO());
      Assert::IsFalse(KDTreeRoot::isLeaf(rootChildren.childB), L"child B (20 boxes) is inner", LINE_INFO());

      const NaiveKDTreeTraverser<FacetIntersection> traverser{};
      FacetIntersection intersection{};

      // the last box of the right cluster ends at x = 20.95 + 0.02
      const Ray fromRight{
          Float4{static_cast<Float>(30), Zero<Float>(), Zero<Float>(), Zero<Float>()},
          Float4{NegativeOne<Float>(), Zero<Float>(), Zero<Float>(), Zero<Float>()}
      };
      const RayCast rightCast{fromRight, Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(100)};
      const CountingBoxNodesTraverser rightCounting{};
      const auto rightDistance =
          traverser.findNearestIntersection(rightCounting, *fix.root, rightCast, nullptr, intersection);
      Assert::AreEqual(
          static_cast<Float>(9.03), rightDistance, static_cast<Float>(0.001),
          L"from +x: nearest box of the right cluster", LINE_INFO()
      );
      Assert::AreEqual(2, rightCounting.leafCalls, L"from +x: only child B's leaves", LINE_INFO());

      // the first box of the left cluster starts at x = -0.02; child A is nearer and comes first anyway
      const Ray fromLeft{Float4{static_cast<Float>(-10), Zero<Float>(), Zero<Float>(), Zero<Float>()}, OneX<Float4>()};
      const RayCast leftCast{fromLeft, Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(100)};
      const CountingBoxNodesTraverser leftCounting{};
      const auto leftDistance =
          traverser.findNearestIntersection(leftCounting, *fix.root, leftCast, nullptr, intersection);
      Assert::AreEqual(
          static_cast<Float>(9.98), leftDistance, static_cast<Float>(0.001),
          L"from -x: nearest box of the left cluster", LINE_INFO()
      );
      Assert::AreEqual(2, leftCounting.leafCalls, L"from -x: only child A's leaves", LINE_INFO());
    }

    TEST_METHOD(wideTraverserMatchesNaive) {
      // The wide traverser against the naive one on random box trees from both balancers: a single-leaf root (3
      // boxes) and irregular trees with wide nodes of every lane count from 2 up. Random and axis-parallel rays
      // (infinite reciprocals, and NaN slabs where the origin lies on a box face), with a long and a short reach.
      // Nearest: same distance and box. Any-hit: same outcome and, as the leaves come in the same order, the same box.
      const NaiveKDTreeTraverser<FacetIntersection> naive{};
      const WideKDTreeTraverser<FacetIntersection> wide{};
      auto generator = std::mt19937{0x5eed1234u};
      // drawn as floats, so that both precisions build the same trees (as doubles, they draw other numbers)
      const auto uniform = [&generator](const Float low, const Float high) {
        return static_cast<Float>(
            std::uniform_real_distribution<float>(static_cast<float>(low), static_cast<float>(high))(generator)
        );
      };

      std::array<int, KDTreeWideNode::Width + 1> wideNodesByLanes{};
      auto nearestHits = 0;
      auto anyHits = 0;
      for (const auto boxCount : {3, 24, 80, 300}) {
        for (const auto sah : {false, true}) {
          BoxTreeFixture fix;
          for (int i = 0; i < boxCount; ++i) {
            const auto center = Float4{
                uniform(static_cast<Float>(-5), static_cast<Float>(5)),
                uniform(static_cast<Float>(-5), static_cast<Float>(5)),
                uniform(static_cast<Float>(-5), static_cast<Float>(5)), Zero<Float>()
            };
            const auto half = Float4{
                uniform(static_cast<Float>(0.05), static_cast<Float>(0.6)),
                uniform(static_cast<Float>(0.05), static_cast<Float>(0.6)),
                uniform(static_cast<Float>(0.05), static_cast<Float>(0.6)), Zero<Float>()
            };
            auto box = std::make_unique<Box>(center - half, center + half);
            fix.nodes.push_back(box.get());
            fix.ownedBoxes.push_back(std::move(box));
          }
          fix.root = sah ? BruteForceSAHKDTreeBalancer{}.build(fix.nodes) : MedianKDTreeBalancer{}.build(fix.nodes);
          if (boxCount == 3) {
            Assert::IsTrue(KDTreeRoot::isLeaf(fix.root->wideRootLink), L"3 boxes: single-leaf root", LINE_INFO());
          }
          for (const auto &node : fix.root->wideNodes) {
            ++wideNodesByLanes[std::popcount(node.lanes)];
          }

          const auto faceMinimum = fix.ownedBoxes.front()->getBounding().minimum;
          for (int i = 0; i < 400; ++i) {
            auto origin = Float4{
                uniform(static_cast<Float>(-8), static_cast<Float>(8)),
                uniform(static_cast<Float>(-8), static_cast<Float>(8)),
                uniform(static_cast<Float>(-8), static_cast<Float>(8)), One<Float>()
            };
            auto direction = Float4{
                uniform(NegativeOne<Float>(), One<Float>()), uniform(NegativeOne<Float>(), One<Float>()),
                uniform(NegativeOne<Float>(), One<Float>()), Zero<Float>()
            };
            if (i % 4 == 1 || i % 4 == 3) {
              // aimed at a box, so that enough rays hit
              const auto &target = *fix.ownedBoxes[static_cast<std::size_t>(i) % fix.ownedBoxes.size()];
              direction = center(target.getBounding()) - origin;
              direction[3] = Zero<Float>();
            }
            if (i % 4 == 0) {
              const auto sign = i % 8 == 0 ? One<Float>() : NegativeOne<Float>();
              const auto axis = (i / 4) % 3;
              direction = Float4{
                  axis == 0 ? sign : Zero<Float>(), axis == 1 ? sign : Zero<Float>(), axis == 2 ? sign : Zero<Float>(),
                  Zero<Float>()
              };
              if (i % 16 == 4) {
                // on the first box's minimum face along the next axis: 0 * inf = NaN in that slab
                const auto other = (axis + 1) % 3;
                origin[other] = faceMinimum[other];
              }
            }
            const Ray ray{origin, normalize3(direction)};
            const RayCast rayCast{
                ray, Zero<Float4::VectorBoolType>(), Size2(0, 0),
                i % 2 == 0 ? static_cast<Float>(100) : static_cast<Float>(6)
            };

            FacetIntersection naiveHit{};
            FacetIntersection wideHit{};
            const auto naiveNearest =
                naive.findNearestIntersection(fix.nodesTraverser, *fix.root, rayCast, nullptr, naiveHit);
            const auto wideNearest =
                wide.findNearestIntersection(fix.nodesTraverser, *fix.root, rayCast, nullptr, wideHit);
            Assert::AreEqual(naiveNearest, wideNearest, L"nearest distance", LINE_INFO());
            if (naiveNearest < rayCast.maxDistance) {
              Assert::IsTrue(naiveHit.node == wideHit.node, L"nearest box", LINE_INFO());
              ++nearestHits;
            }

            FacetIntersection naiveAny{};
            FacetIntersection wideAny{};
            const auto naiveAnyDistance =
                naive.findAnyIntersection(fix.nodesTraverser, *fix.root, rayCast, nullptr, naiveAny);
            const auto wideAnyDistance =
                wide.findAnyIntersection(fix.nodesTraverser, *fix.root, rayCast, nullptr, wideAny);
            Assert::AreEqual(naiveAnyDistance, wideAnyDistance, L"any-hit distance", LINE_INFO());
            if (naiveAnyDistance < rayCast.maxDistance) {
              Assert::IsTrue(naiveAny.node == wideAny.node, L"any-hit box", LINE_INFO());
              ++anyHits;
            }
          }
        }
      }
      for (auto lanes = Two<ASizeT>(); lanes <= KDTreeWideNode::Width; ++lanes) {
        const auto message = L"wide nodes with " + std::to_wstring(lanes) + L" lanes";
        Assert::IsTrue(wideNodesByLanes[lanes] > 0, message.c_str(), LINE_INFO());
      }
      Assert::IsTrue(nearestHits > 500 && anyHits > 500, L"enough hits to compare", LINE_INFO());
    }

    TEST_METHOD(raysInSplitPlanesFindTheBoxes) {
      // Boxes side by side in a grid, some left out: their faces lie in the split planes and in the faces of the nodes'
      // boxes. Rays along the axes at multiples of half a box run in those planes or through the boxes' middles; both
      // traversers find what testing every box finds.
      for (const auto sah : {false, true}) {
        BoxTreeFixture fix;
        auto generator = std::mt19937{0x5eed4321u};
        constexpr auto Cells = 6;
        for (auto i = 0; i < Cells * Cells * Cells; ++i) {
          if (generator() % 3 != 0) {
            continue;
          }
          const auto minimum = Float4{
              static_cast<Float>(i % Cells), static_cast<Float>(i / Cells % Cells),
              static_cast<Float>(i / (Cells * Cells)), One<Float>()
          };
          auto box = std::make_unique<Box>(minimum, oneW(minimum + One<Float4>()));
          fix.nodes.push_back(box.get());
          fix.ownedBoxes.push_back(std::move(box));
        }
        fix.root = sah ? BruteForceSAHKDTreeBalancer{}.build(fix.nodes) : MedianKDTreeBalancer{}.build(fix.nodes);
        Assert::IsFalse(KDTreeRoot::isLeaf(fix.root->wideRootLink), L"inner nodes", LINE_INFO());

        const NaiveKDTreeTraverser<FacetIntersection> naive{};
        const WideKDTreeTraverser<FacetIntersection> wide{};
        for (auto axis = 0; axis < 3; ++axis) {
          for (auto position = 0; position < (2 * Cells + 1) * (2 * Cells + 1); ++position) {
            for (const auto sign : {One<Float>(), NegativeOne<Float>()}) {
              auto origin = OneW<Float4>(), direction = Zero<Float4>();
              origin[axis] = sign > Zero<Float>() ? NegativeTwo<Float>() : static_cast<Float>(Cells) + Two<Float>();
              origin[(axis + 1) % 3] = Half<Float>() * static_cast<Float>(position % (2 * Cells + 1));
              origin[(axis + 2) % 3] = Half<Float>() * static_cast<Float>(position / (2 * Cells + 1));
              direction[axis] = sign;
              const RayCast rayCast{
                  Ray{origin, direction}, Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(100)
              };

              FacetIntersection intersection{};
              const auto expected =
                  fix.nodesTraverser.findNearestIntersection(fix.nodes, rayCast, nullptr, intersection);
              for (const KDTreeTraverser<FacetIntersection> *traverser :
                   std::initializer_list<const KDTreeTraverser<FacetIntersection> *>{&naive, &wide}) {
                const auto *const message = traverser == &wide ? L"wide" : L"naive";
                Assert::AreEqual(
                    expected,
                    traverser->findNearestIntersection(fix.nodesTraverser, *fix.root, rayCast, nullptr, intersection),
                    message, LINE_INFO()
                );
                Assert::AreEqual(
                    expected < rayCast.maxDistance,
                    traverser->findAnyIntersection(fix.nodesTraverser, *fix.root, rayCast, nullptr, intersection) <
                        rayCast.maxDistance,
                    message, LINE_INFO()
                );
              }
            }
          }
        }
      }
    }

    TEST_METHOD(wideTraverserStackHoldsMaxDepthTree) {
      // A tree of KDTreeRoot::MaxDepth node levels whose boxes all contain the ray, with empty leaves: every wide node
      // has all lanes hit and defers all but its first, which continues down. Both queries fill the stack up to its
      // bound, which the traverser's asserts check in Debug, and call every leaf.
      KDTreeRoot root;
      const AxisAlignedBoundingBox box{zeroW(NegativeOne<Float4>()), zeroW(One<Float4>())};
      root.rootBounding = box;
      root.rootLink = addBlockChain(root, box, One<ASizeT>(), true);
      root.treeDepth = KDTreeRoot::MaxDepth;
      root.buildWideNodes();
      for (const auto &node : root.wideNodes) {
        Assert::AreEqual(KDTreeWideNode::Width, static_cast<ASizeT>(std::popcount(node.lanes)), L"full wide nodes",
                         LINE_INFO());
      }

      const Ray ray{Float4{static_cast<Float>(-10), Zero<Float>(), Zero<Float>(), Zero<Float>()}, OneX<Float4>()};
      const RayCast rayCast{ray, Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(100)};
      const auto leaves = static_cast<int>(root.leaves.size());
      const NaiveKDTreeTraverser<FacetIntersection> naive{};
      const WideKDTreeTraverser<FacetIntersection> wide{};
      for (const KDTreeTraverser<FacetIntersection> *traverser :
           std::initializer_list<const KDTreeTraverser<FacetIntersection> *>{&naive, &wide}) {
        FacetIntersection intersection{};
        CountingBoxNodesTraverser nearestCounting;
        Assert::AreEqual(static_cast<Float>(100),
                         traverser->findNearestIntersection(nearestCounting, root, rayCast, nullptr, intersection),
                         L"nearest: no hit", LINE_INFO());
        Assert::AreEqual(leaves, nearestCounting.leafCalls, L"nearest: every leaf", LINE_INFO());
        CountingBoxNodesTraverser anyCounting;
        Assert::AreEqual(
            static_cast<Float>(100), traverser->findAnyIntersection(anyCounting, root, rayCast, nullptr, intersection),
            L"any-hit: no hit", LINE_INFO()
        );
        Assert::AreEqual(leaves, anyCounting.leafCalls, L"any-hit: every leaf", LINE_INFO());
      }
    }

    TEST_METHOD(naiveTraverserAnyHitThroughBothChildren) {

      auto fix = makeBoxesAlongX(64);
      const NaiveKDTreeTraverser<FacetIntersection> traverser{};
      FacetIntersection intersection{};

      const Ray alongX{Float4{static_cast<Float>(-10), Zero<Float>(), Zero<Float>(), Zero<Float>()}, OneX<Float4>()};
      const RayCast hitting{alongX, Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(100)};
      const auto distance =
          traverser.findAnyIntersection(fix.nodesTraverser, *fix.root, hitting, nullptr, intersection);
      Assert::IsTrue(distance < static_cast<Float>(100), L"some box is hit", LINE_INFO());
      Assert::IsNotNull(intersection.node, L"hit node set", LINE_INFO());

      const Ray between{
          Float4{static_cast<Float>(-10), static_cast<Float>(0.45), Zero<Float>(), Zero<Float>()}, OneX<Float4>()
      };
      const RayCast missing{between, Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(100)};
      const auto missDistance =
          traverser.findAnyIntersection(fix.nodesTraverser, *fix.root, missing, nullptr, intersection);
      Assert::AreEqual(static_cast<Float>(100), missDistance, L"ray just above all boxes misses", LINE_INFO());
    }

    TEST_METHOD(voxelizationTraverserReportsLeafBoundings) {
      // The voxelization traverser is a debug view: it intersects the leaf boundings, not the geometry, and sets no
      // node. 64 boxes force inner nodes, three boxes keep the whole tree a single leaf.
      BoxTreeFixture split;
      const Float4 size{zeroW(Float4(static_cast<Float>(0.4)))};
      for (int i = 0; i < 64; ++i) {
        const auto center = Float4{static_cast<Float>(i) * One<Float>(), Zero<Float>(), Zero<Float>(), Zero<Float>()};
        auto box = std::make_unique<Box>(center - size, center + size);
        split.nodes.push_back(box.get());
        split.ownedBoxes.push_back(std::move(box));
      }
      const MedianKDTreeBalancer balancer{};
      split.root = balancer.build(split.nodes);
      Assert::IsFalse(KDTreeRoot::isLeaf(split.root->rootLink), L"64 boxes should split", LINE_INFO());

      const VoxelizationKDTreeTraverser<FacetIntersection> traverser{};
      const Ray upwards{Float4{Zero<Float>(), static_cast<Float>(-5), Zero<Float>(), Zero<Float>()}, OneY<Float4>()};
      const RayCast hitting{upwards, Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(100)};
      FacetIntersection intersection{};
      intersection.node = split.nodes.front();

      auto distance =
          traverser.findNearestIntersection(split.nodesTraverser, *split.root, hitting, nullptr, intersection);
      Assert::AreEqual(
          static_cast<Float>(4.6), distance, static_cast<Float>(0.001), L"enters the leaf bounding at y=-0.4",
          LINE_INFO()
      );
      Assert::IsNull(intersection.node, L"no geometry node for a leaf bounding", LINE_INFO());

      distance = traverser.findAnyIntersection(split.nodesTraverser, *split.root, hitting, nullptr, intersection);
      Assert::AreEqual(
          static_cast<Float>(4.6), distance, static_cast<Float>(0.001), L"any hit also reports the leaf bounding",
          LINE_INFO()
      );

      const Ray above{Float4{Zero<Float>(), static_cast<Float>(5), Zero<Float>(), Zero<Float>()}, OneX<Float4>()};
      const RayCast missing{above, Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(100)};
      distance = traverser.findNearestIntersection(split.nodesTraverser, *split.root, missing, nullptr, intersection);
      Assert::AreEqual(static_cast<Float>(100), distance, L"miss returns maxDistance", LINE_INFO());

      auto single = makeThreeBoxesOnXAxis();
      Assert::IsTrue(KDTreeRoot::isLeaf(single.root->rootLink), L"three boxes stay a single leaf", LINE_INFO());
      const Ray alongX{Float4{static_cast<Float>(-10), Zero<Float>(), Zero<Float>(), Zero<Float>()}, OneX<Float4>()};
      const RayCast throughRoot{alongX, Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(100)};
      distance =
          traverser.findNearestIntersection(single.nodesTraverser, *single.root, throughRoot, nullptr, intersection);
      Assert::AreEqual(
          static_cast<Float>(6.5), distance, static_cast<Float>(0.001), L"enters the root leaf bounding at x=-3.5",
          LINE_INFO()
      );
    }
  };
}
