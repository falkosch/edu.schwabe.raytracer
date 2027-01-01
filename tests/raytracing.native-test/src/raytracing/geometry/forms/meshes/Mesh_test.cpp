#include "raytracing_tests.h"

#include "../form_ray_checks.h"

#include <raytracing/common/float_array.h>

#include <array>

#include "../../../common/TempFile.h"

#include "raytracing/geometry/forms/Box.h"
#include "raytracing/geometry/forms/csg/CSGNode.h"
#include "raytracing/geometry/forms/meshes/Mesh.h"
#include "raytracing/geometry/forms/meshes/MeshGeometryNode.h"
#include "raytracing/geometry/partitioning/treebalancer/BruteForceSAHKDTreeBalancer.h"
#include "raytracing/geometry/partitioning/treebalancer/MedianKDTreeBalancer.h"
#include "raytracing/geometry/partitioning/treebalancer/ObjectSAHKDTreeBalancer.h"
#include "raytracing/geometry/partitioning/treetraverser/NaiveKDTreeTraverser.h"
#include "raytracing/geometry/partitioning/treetraverser/WideKDTreeTraverser.h"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <limits>
#include <memory>
#include <random>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

namespace raytracer::test {
  namespace {
    // Counts the queries the mesh hands to its traverser, then traverses with the wide traverser
    class CountingKDTreeTraverser : public KDTreeTraverser<FacetIntersection> {
    public:
      mutable int queries = 0;

      Float findNearestIntersection(
          const GeometryNodesTraverser<FacetIntersection> &geometryNodesTraverser, const KDTreeRoot &root,
          const RayCast &rayCast, const FacetIntersection *const originIntersection,
          FacetIntersection &intersectionOut
      ) const noexcept override {
        ++queries;
        return traverser.findNearestIntersection(
            geometryNodesTraverser, root, rayCast, originIntersection, intersectionOut
        );
      }

      Float findAnyIntersection(
          const GeometryNodesTraverser<FacetIntersection> &geometryNodesTraverser, const KDTreeRoot &root,
          const RayCast &rayCast, const FacetIntersection *const originIntersection,
          FacetIntersection &intersectionOut
      ) const noexcept override {
        ++queries;
        return traverser.findAnyIntersection(
            geometryNodesTraverser, root, rayCast, originIntersection, intersectionOut
        );
      }

    private:
      WideKDTreeTraverser<FacetIntersection> traverser;
    };

    ASizeT facetIndexOf(const FacetIntersection &intersection) {
      const auto *node = dynamic_cast<const MeshGeometryNode *>(intersection.node);
      Assert::IsNotNull(node, L"hit a mesh facet", LINE_INFO());
      return node->index();
    }

    // Rays from outside towards points in the cube and from inside the cube in any direction
    std::vector<Ray> cubeRays() {
      auto generator = std::mt19937{0x5eed1234u};
      auto uniform = std::uniform_real_distribution<Float>(NegativeOne<Float>(), One<Float>());
      std::vector<Ray> rays;
      for (auto i = 0; i < 32; ++i) {
        const auto origin = Float4{
            static_cast<Float>(3) * uniform(generator), static_cast<Float>(3) * uniform(generator),
            static_cast<Float>(-3), One<Float>()
        };
        const auto target = Float4{
            Half<Float>() * uniform(generator), Half<Float>() * uniform(generator), Half<Float>() * uniform(generator),
            One<Float>()
        };
        rays.emplace_back(origin, normalize3(target - origin));
        const auto inside = Float4{
            static_cast<Float>(0.4) * uniform(generator), static_cast<Float>(0.4) * uniform(generator),
            static_cast<Float>(0.4) * uniform(generator), One<Float>()
        };
        const auto direction = Float4{uniform(generator), uniform(generator), uniform(generator), Zero<Float>()};
        rays.emplace_back(inside, normalize3(direction));
      }
      return rays;
    }

    // Two hits on the same facet have its flat normal bit for bit, wherever the mesh keeps its planes (per facet, in
    // its leaves' blocks, or computed anew), and the same smooth normal and texture coordinates up to the rounding of
    // the tests' barycentric coordinates
    void assertSameSurface(const FacetIntersection &expected, const FacetIntersection &actual) {
      constexpr auto Tolerance = static_cast<Float>(1e-4);
      Assert::IsTrue(allTrue(expected.surfaceNormal == actual.surfaceNormal), L"flat normal", LINE_INFO());
      Assert::IsTrue(allTrue(expected.msSurfaceNormal == actual.msSurfaceNormal), L"flat normal", LINE_INFO());
      Assert::IsTrue(
          allTrue(vectorization::abs(expected.smoothedNormal - actual.smoothedNormal) <= Float4(Tolerance)), L"smooth normal",
          LINE_INFO()
      );
      Assert::IsTrue(
          allTrue(vectorization::abs(expected.texCoords - actual.texCoords) <= Float4(Tolerance)), L"texture coordinates",
          LINE_INFO()
      );
    }

    // Every ray in every culling mode, also continued from its hit facet as a secondary ray, must hit the same facet
    // of both meshes at the same distance, with the same surface. Returns the count of nearest hits.
    int assertSameIntersections(const Mesh &expected, const Mesh &actual) {
      // relative to distances of up to about 6; the KD-tree's leaves take the block test, whose FMA chains differ in
      // the last bits
      constexpr auto DistanceTolerance = static_cast<Float>(1e-5);
      auto hits = 0;
      for (const auto culling : {-1, 0, 1}) {
        for (const auto &ray : cubeRays()) {
          const RayCast rayCast{ray, cullingOrientationToMask(culling), Size2(0, 0), static_cast<Float>(100)};
          auto expectedHit = FacetIntersection{};
          auto actualHit = FacetIntersection{};
          const auto expectedDistance = expected.findNearestIntersection(rayCast, nullptr, expectedHit);
          const auto actualDistance = actual.findNearestIntersection(rayCast, nullptr, actualHit);
          Assert::AreEqual(expectedDistance, actualDistance, DistanceTolerance, L"nearest distance", LINE_INFO());

          auto expectedAny = FacetIntersection{};
          auto actualAny = FacetIntersection{};
          Assert::AreEqual(
              expected.findAnyIntersection(rayCast, nullptr, expectedAny) < rayCast.maxDistance,
              actual.findAnyIntersection(rayCast, nullptr, actualAny) < rayCast.maxDistance, L"any hit", LINE_INFO()
          );
          if (expectedDistance >= rayCast.maxDistance) {
            continue;
          }
          ++hits;
          Assert::AreEqual(facetIndexOf(expectedHit), facetIndexOf(actualHit), L"nearest facet", LINE_INFO());
          assertSameSurface(expectedHit, actualHit);

          // the secondary ray from the hit facet must skip it
          const RayCast continued{
              Ray{ray.origin + ray.direction * Float4(expectedDistance), ray.direction},
              cullingOrientationToMask(culling), Size2(0, 0), static_cast<Float>(100)
          };
          auto expectedNext = FacetIntersection{};
          auto actualNext = FacetIntersection{};
          const auto expectedNextDistance = expected.findNearestIntersection(continued, &expectedHit, expectedNext);
          const auto actualNextDistance = actual.findNearestIntersection(continued, &actualHit, actualNext);
          Assert::AreEqual(
              expectedNextDistance, actualNextDistance, DistanceTolerance, L"secondary distance", LINE_INFO()
          );
          if (expectedNextDistance < continued.maxDistance) {
            Assert::AreEqual(facetIndexOf(expectedNext), facetIndexOf(actualNext), L"secondary facet", LINE_INFO());
          }
        }
      }
      return hits;
    }

    constexpr int SphereRings = 16;
    constexpr int SphereSegments = 32;
    constexpr ASizeT SphereFaces = 2 * (SphereRings - 1) * SphereSegments;

    // Writes a sphere of rings around the y axis, with a vertex at each pole
    void writeSphere(const TempFile &file) {
      std::ofstream off{file.path};
      off << "OFF" << '\n' << (SphereRings - 1) * SphereSegments + 2 << ' ' << SphereFaces << " 0" << '\n';
      off << "0 1 0" << '\n';
      for (auto ring = 1; ring < SphereRings; ++ring) {
        const auto polar = Pi<Float>() * static_cast<Float>(ring) / static_cast<Float>(SphereRings);
        for (auto segment = 0; segment < SphereSegments; ++segment) {
          const auto around =
              Two<Float>() * Pi<Float>() * static_cast<Float>(segment) / static_cast<Float>(SphereSegments);
          off << std::sin(polar) * std::cos(around) << ' ' << std::cos(polar) << ' '
              << std::sin(polar) * std::sin(around) << '\n';
        }
      }
      off << "0 -1 0" << '\n';

      const auto vertex = [](const int ring, const int segment) {
        return 1 + (ring - 1) * SphereSegments + segment % SphereSegments;
      };
      const auto last = (SphereRings - 1) * SphereSegments + 1;
      for (auto segment = 0; segment < SphereSegments; ++segment) {
        off << "3 0 " << vertex(1, segment + 1) << ' ' << vertex(1, segment) << '\n';
        off << "3 " << last << ' ' << vertex(SphereRings - 1, segment) << ' ' << vertex(SphereRings - 1, segment + 1)
            << '\n';
        for (auto ring = 1; ring < SphereRings - 1; ++ring) {
          off << "3 " << vertex(ring, segment) << ' ' << vertex(ring, segment + 1) << ' ' << vertex(ring + 1, segment)
              << '\n';
          off << "3 " << vertex(ring + 1, segment) << ' ' << vertex(ring, segment + 1) << ' '
              << vertex(ring + 1, segment + 1) << '\n';
        }
      }
    }

    template <typename Traverser, typename Balancer>
    std::unique_ptr<Mesh> loadSphere(const TempFile &file) {
      return Mesh::loadFromOffFile(
          file.str(), false, std::make_unique<Traverser>(), std::make_unique<Balancer>()
      );
    }

    // A loft at the origin (a square of half size 0.25 from y = -1 to 1) and cubes of side 0.5 in a row along x, from
    // x = 2 on, one every 2
    std::unique_ptr<Mesh> slabsInARow(const int count) {
      const auto quarter = static_cast<Float>(0.25);
      const std::vector square{
          Float2(-quarter), Float2(quarter, -quarter), Float2(quarter), Float2(-quarter, quarter)
      };
      std::vector<std::array<Float4, 8>> slabs;
      for (auto i = 0; i < count; ++i) {
        const auto low = static_cast<Float>(2 + 2 * i);
        const auto high = low + Half<Float>();
        slabs.push_back({
            Float4(low, -quarter, -quarter, One<Float>()), Float4(high, -quarter, -quarter, One<Float>()),
            Float4(high, quarter, -quarter, One<Float>()), Float4(low, quarter, -quarter, One<Float>()),
            Float4(low, -quarter, quarter, One<Float>()), Float4(high, -quarter, quarter, One<Float>()),
            Float4(high, quarter, quarter, One<Float>()), Float4(low, quarter, quarter, One<Float>())
        });
      }
      return Mesh::buildLoftMesh(
          square, square, std::make_unique<WideKDTreeTraverser<FacetIntersection>>(),
          std::make_unique<ObjectSAHKDTreeBalancer>(), nullptr, slabs
      );
    }

    // The vertices turned about the y axis by an angle that grows with their height, by the turn at y = 1
    std::vector<Float4> twisted(const std::vector<Float4> &vertices, const Float turn) {
      std::vector<Float4> positions;
      for (const auto &vertex : vertices) {
        const auto sine = std::sin(turn * y(vertex)), cosine = std::cos(turn * y(vertex));
        positions.emplace_back(
            cosine * x(vertex) + sine * z(vertex), y(vertex), cosine * z(vertex) - sine * x(vertex), One<Float>()
        );
      }
      return positions;
    }
  }

  TEST_CLASS(MeshTest) {
    // Mesh::buildXxxMesh static helpers without a traverser and a balancer build a mesh without a
    // KD-tree, so findNearestIntersection takes the brute-force fallback over the geometryNodes list.
    // Given both, they wire the KD-tree as loadFromOffFile does. Note: setupMesh() rescales/translates
    // the input vertices via computeStandardMesh() — the input shape is centered at the origin and
    // uniformly scaled to fit within [-0.5, 0.5] along the axes with non-zero extent.
    static std::unique_ptr<Mesh> makeTriangleMesh() {
      return Mesh::buildTriangleMesh();
    }

    static std::unique_ptr<Mesh> makeCubeMesh() {
      return Mesh::buildCubeMesh();
    }

  public:
    TEST_METHOD(buildTriangleMeshHasOneFacet) {
      auto mesh = makeTriangleMesh();
      Assert::AreEqual(ASizeT{1}, mesh->getFaceCount(), L"triangle mesh face count", LINE_INFO());
    }

    TEST_METHOD(buildCubeMeshHasTwelveFacets) {
      auto mesh = makeCubeMesh();
      Assert::AreEqual(ASizeT{12}, mesh->getFaceCount(), L"cube mesh face count", LINE_INFO());
    }

    TEST_METHOD(triangleMeshBoundingIsRecenteredAndScaled) {
      // Input triangle (-0.5,0,0), (0,1,0), (0.5,0,0) has bounds [-0.5, 0]..[0.5, 1] (z-extent 0).
      // computeStandardMesh recenters at origin and uniformly scales by 1/min(extent) over non-zero
      // axes; here both x and y extents are 1 so scale is 1. Result bounding is [-0.5, -0.5, 0]..
      // [0.5, 0.5, 0].
      auto mesh = makeTriangleMesh();
      const auto box = mesh->getBounding();
      Assert::AreEqual(-Half<Float>(), x(box.minimum), static_cast<Float>(0.001), L"min x", LINE_INFO());
      Assert::AreEqual(-Half<Float>(), y(box.minimum), static_cast<Float>(0.001), L"min y", LINE_INFO());
      Assert::AreEqual(Half<Float>(), x(box.maximum), static_cast<Float>(0.001), L"max x", LINE_INFO());
      Assert::AreEqual(Half<Float>(), y(box.maximum), static_cast<Float>(0.001), L"max y", LINE_INFO());
    }

    TEST_METHOD(cubeMeshBoundingIsRecenteredAndScaled) {
      // Input cube spans [-1, 1]^3. After computeStandardMesh: scale 1/2, centered → [-0.5, 0.5]^3.
      auto mesh = makeCubeMesh();
      const auto box = mesh->getBounding();
      Assert::AreEqual(-Half<Float>(), x(box.minimum), static_cast<Float>(0.001), L"min x", LINE_INFO());
      Assert::AreEqual(-Half<Float>(), y(box.minimum), static_cast<Float>(0.001), L"min y", LINE_INFO());
      Assert::AreEqual(-Half<Float>(), z(box.minimum), static_cast<Float>(0.001), L"min z", LINE_INFO());
      Assert::AreEqual(Half<Float>(), x(box.maximum), static_cast<Float>(0.001), L"max x", LINE_INFO());
      Assert::AreEqual(Half<Float>(), y(box.maximum), static_cast<Float>(0.001), L"max y", LINE_INFO());
      Assert::AreEqual(Half<Float>(), z(box.maximum), static_cast<Float>(0.001), L"max z", LINE_INFO());
    }

    TEST_METHOD(findNearestIntersectionTriangleHit) {
      // Rescaled triangle vertices: (-0.5, -0.5, 0), (0, 0.5, 0), (0.5, -0.5, 0). y=-0.25 is inside.
      auto mesh = makeTriangleMesh();
      const Ray ray{
          Float4{Zero<Float>(), static_cast<Float>(-0.25), static_cast<Float>(-5), One<Float>()}, OneZ<Float4>()
      };
      const RayCast rayCast{ray, Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(100)};
      FacetIntersection intersection{};

      const auto distance = mesh->findNearestIntersection(rayCast, nullptr, intersection);

      Assert::AreEqual(
          static_cast<Float>(5), distance, static_cast<Float>(0.001), L"hit triangle plane at z=0", LINE_INFO()
      );
    }

    TEST_METHOD(findNearestIntersectionTriangleMiss) {
      auto mesh = makeTriangleMesh();
      const Ray ray{Float4{Zero<Float>(), static_cast<Float>(5), static_cast<Float>(-5), One<Float>()}, OneZ<Float4>()};
      const RayCast rayCast{ray, Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(100)};
      FacetIntersection intersection{};

      const auto distance = mesh->findNearestIntersection(rayCast, nullptr, intersection);

      Assert::AreEqual(static_cast<Float>(100), distance, L"miss should return maxDistance", LINE_INFO());
    }

    TEST_METHOD(findNearestIntersectionTriangleMissAboveSlope) {
      // Far corner of bounding box that is outside the triangle: (0.4, 0.4) — above and right of
      // the right slope edge.
      auto mesh = makeTriangleMesh();
      const Ray ray{
          Float4{static_cast<Float>(0.4), static_cast<Float>(0.4), static_cast<Float>(-5), One<Float>()}, OneZ<Float4>()
      };
      const RayCast rayCast{ray, Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(100)};
      FacetIntersection intersection{};

      const auto distance = mesh->findNearestIntersection(rayCast, nullptr, intersection);

      Assert::AreEqual(static_cast<Float>(100), distance, L"corner outside triangle should miss", LINE_INFO());
    }

    TEST_METHOD(findNearestIntersectionCubeFromOutside) {
      // Rescaled cube spans [-0.5, 0.5]^3. Ray from z=-5 hits -z face at z=-0.5 (distance 4.5).
      // Offset ray.x from the diagonal edge between the two -z-face triangles: Havel rejects hits
      // on the shared edge.
      auto mesh = makeCubeMesh();
      const Ray ray{
          Float4{static_cast<Float>(0.1), static_cast<Float>(0.2), static_cast<Float>(-5), One<Float>()}, OneZ<Float4>()
      };
      const RayCast rayCast{ray, Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(100)};
      FacetIntersection intersection{};

      const auto distance = mesh->findNearestIntersection(rayCast, nullptr, intersection);

      Assert::AreEqual(
          static_cast<Float>(4.5), distance, static_cast<Float>(0.001), L"hit -z face at z=-0.5", LINE_INFO()
      );
    }

    TEST_METHOD(findNearestIntersectionCubeMiss) {
      auto mesh = makeCubeMesh();
      const Ray ray{
          Float4{static_cast<Float>(5), static_cast<Float>(5), static_cast<Float>(-5), One<Float>()}, OneZ<Float4>()
      };
      const RayCast rayCast{ray, Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(100)};
      FacetIntersection intersection{};

      const auto distance = mesh->findNearestIntersection(rayCast, nullptr, intersection);

      Assert::AreEqual(static_cast<Float>(100), distance, L"ray outside cube should miss", LINE_INFO());
    }

    TEST_METHOD(findNearestIntersectionTriangleSetsNormal) {
      // Triangle vertices in winding order (-0.5,-0.5,0), (0,0.5,0), (0.5,-0.5,0). cross3(edge1,
      // edge2) gives (0,0,-1), so the flat normal points in -z and faces toward the camera at -5.
      auto mesh = makeTriangleMesh();
      const Ray ray{
          Float4{Zero<Float>(), static_cast<Float>(-0.25), static_cast<Float>(-5), One<Float>()}, OneZ<Float4>()
      };
      const RayCast rayCast{ray, Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(100)};
      const auto intersection = nearestHit(*mesh, rayCast);

      Assert::AreEqual(
          Zero<Float>(), x(intersection.surfaceNormal), static_cast<Float>(0.001), L"normal x", LINE_INFO()
      );
      Assert::AreEqual(
          Zero<Float>(), y(intersection.surfaceNormal), static_cast<Float>(0.001), L"normal y", LINE_INFO()
      );
      Assert::AreEqual(
          NegativeOne<Float>(), z(intersection.surfaceNormal), static_cast<Float>(0.001),
          L"normal z (flat normal is -z)", LINE_INFO()
      );
    }

    TEST_METHOD(findNearestIntersectionTriangleSetsVertex) {
      auto mesh = makeTriangleMesh();
      const Ray ray{
          Float4{Zero<Float>(), static_cast<Float>(-0.25), static_cast<Float>(-5), One<Float>()}, OneZ<Float4>()
      };
      const RayCast rayCast{ray, Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(100)};
      const auto intersection = nearestHit(*mesh, rayCast);

      Assert::AreEqual(Zero<Float>(), x(intersection.vertex), static_cast<Float>(0.001), L"vertex x", LINE_INFO());
      Assert::AreEqual(
          static_cast<Float>(-0.25), y(intersection.vertex), static_cast<Float>(0.001), L"vertex y", LINE_INFO()
      );
      Assert::AreEqual(Zero<Float>(), z(intersection.vertex), static_cast<Float>(0.001), L"vertex z", LINE_INFO());
    }

    TEST_METHOD(findNearestIntersectionTriangleSetsTexCoords) {
      auto mesh = makeTriangleMesh();
      const Ray ray{
          Float4{Zero<Float>(), static_cast<Float>(-0.25), static_cast<Float>(-5), One<Float>()}, OneZ<Float4>()
      };
      const RayCast rayCast{ray, Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(100)};
      const auto intersection = nearestHit(*mesh, rayCast);

      Assert::AreEqual(One<Float>(), w(intersection.texCoords), static_cast<Float>(0.001), L"texCoord w", LINE_INFO());
    }

    TEST_METHOD(findNearestIntersectionBackfaceCulledMisses) {
      // Triangle's flat normal is (0,0,-1). Approaching from +z toward -z is a backface hit
      // (determinant > 0). With cullingMask.x=true the brute-force loop's culledBack check
      // skips the facet.
      auto mesh = makeTriangleMesh();
      const Ray ray{
          Float4{Zero<Float>(), static_cast<Float>(-0.25), static_cast<Float>(5), One<Float>()},
          Float4{Zero<Float>(), Zero<Float>(), NegativeOne<Float>(), Zero<Float>()}
      };
      const auto culling = blend<true, false, false, false>(Zero<Float4::VectorBoolType>(), MaskAll<Float4::VectorBoolType>());
      const RayCast rayCast{ray, culling, Size2(0, 0), static_cast<Float>(100)};
      FacetIntersection intersection{};

      const auto distance = mesh->findNearestIntersection(rayCast, nullptr, intersection);

      Assert::AreEqual(static_cast<Float>(100), distance, L"backface culled should miss", LINE_INFO());
    }

    TEST_METHOD(findNearestIntersectionFrontfaceCulledMisses) {
      auto mesh = makeTriangleMesh();
      const Ray ray{
          Float4{Zero<Float>(), static_cast<Float>(-0.25), static_cast<Float>(-5), One<Float>()}, OneZ<Float4>()
      };
      const auto culling = blend<false, true, false, false>(Zero<Float4::VectorBoolType>(), MaskAll<Float4::VectorBoolType>());
      const RayCast rayCast{ray, culling, Size2(0, 0), static_cast<Float>(100)};
      FacetIntersection intersection{};

      const auto distance = mesh->findNearestIntersection(rayCast, nullptr, intersection);

      Assert::AreEqual(static_cast<Float>(100), distance, L"frontface culled should miss frontface hit", LINE_INFO());
    }

    TEST_METHOD(findNearestIntersectionBeyondMaxDistance) {
      auto mesh = makeTriangleMesh();
      const Ray ray{
          Float4{Zero<Float>(), static_cast<Float>(-0.25), static_cast<Float>(-5), One<Float>()}, OneZ<Float4>()
      };
      const RayCast rayCast{ray, Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(3)};
      FacetIntersection intersection{};

      const auto distance = mesh->findNearestIntersection(rayCast, nullptr, intersection);

      Assert::AreEqual(static_cast<Float>(3), distance, L"hit beyond maxDistance returns maxDistance", LINE_INFO());
    }

    TEST_METHOD(findNearestIntersectionJustWithinMaxDistance) {
      auto mesh = makeTriangleMesh();
      const Ray ray{
          Float4{Zero<Float>(), static_cast<Float>(-0.25), static_cast<Float>(-5), One<Float>()}, OneZ<Float4>()
      };
      const RayCast rayCast{ray, Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(5.001)};
      FacetIntersection intersection{};

      const auto distance = mesh->findNearestIntersection(rayCast, nullptr, intersection);

      Assert::AreEqual(
          static_cast<Float>(5), distance, static_cast<Float>(0.001), L"hit just within maxDistance", LINE_INFO()
      );
    }

    TEST_METHOD(findAnyIntersectionTriangleHit) {
      auto mesh = makeTriangleMesh();
      const Ray ray{
          Float4{Zero<Float>(), static_cast<Float>(-0.25), static_cast<Float>(-5), One<Float>()}, OneZ<Float4>()
      };
      const RayCast rayCast{ray, Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(100)};
      FacetIntersection intersection{};

      const auto distance = mesh->findAnyIntersection(rayCast, nullptr, intersection);

      Assert::AreEqual(
          static_cast<Float>(5), distance, static_cast<Float>(0.001), L"findAny should hit triangle", LINE_INFO()
      );
    }

    TEST_METHOD(findAnyIntersectionTriangleMiss) {
      auto mesh = makeTriangleMesh();
      const Ray ray{Float4{Zero<Float>(), static_cast<Float>(5), static_cast<Float>(-5), One<Float>()}, OneZ<Float4>()};
      const RayCast rayCast{ray, Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(100)};
      FacetIntersection intersection{};

      const auto distance = mesh->findAnyIntersection(rayCast, nullptr, intersection);

      Assert::AreEqual(static_cast<Float>(100), distance, L"findAny miss should return maxDistance", LINE_INFO());
    }

    TEST_METHOD(findNearestIntersectionSelfOcclusion) {
      auto mesh = makeTriangleMesh();
      const Ray ray{
          Float4{Zero<Float>(), static_cast<Float>(-0.25), static_cast<Float>(-5), One<Float>()}, OneZ<Float4>()
      };
      const RayCast rayCast{ray, Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(100)};
      const auto priorHit = nearestHit(*mesh, rayCast);
      Assert::IsNotNull(priorHit.node, L"first cast should record an intersected node", LINE_INFO());

      FacetIntersection followUp{};
      const auto distance = mesh->findNearestIntersection(rayCast, &priorHit, followUp);

      Assert::AreEqual(static_cast<Float>(100), distance, L"self-occlusion should skip the only facet", LINE_INFO());
    }

    TEST_METHOD(findNearestIntersectionSmoothedNormalWithSingleFacet) {
      auto mesh = makeTriangleMesh();
      const Ray ray{
          Float4{Zero<Float>(), static_cast<Float>(-0.25), static_cast<Float>(-5), One<Float>()}, OneZ<Float4>()
      };
      const RayCast rayCast{ray, Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(100)};
      const auto intersection = nearestHit(*mesh, rayCast);

      Assert::AreEqual(z(intersection.surfaceNormal), z(intersection.smoothedNormal), static_cast<Float>(0.001),
                       L"smoothed normal z should match surface normal", LINE_INFO());
    }

    TEST_METHOD(findNearestIntersectionModelSpaceMatchesWorldSpace) {
      auto mesh = makeTriangleMesh();
      const Ray ray{
          Float4{Zero<Float>(), static_cast<Float>(-0.25), static_cast<Float>(-5), One<Float>()}, OneZ<Float4>()
      };
      const RayCast rayCast{ray, Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(100)};
      const auto intersection = nearestHit(*mesh, rayCast);

      Assert::AreEqual(z(intersection.vertex), z(intersection.msVertex), static_cast<Float>(0.001),
                       L"msVertex should match vertex in untransformed mesh", LINE_INFO());
      Assert::AreEqual(z(intersection.surfaceNormal), z(intersection.msSurfaceNormal), static_cast<Float>(0.001),
                       L"msSurfaceNormal should match surfaceNormal", LINE_INFO());
    }

    TEST_METHOD(findNearestIntersectionRayParallelToTriangle) {
      // Ray parallel to triangle plane (z=0) at z = -0.25; should miss.
      auto mesh = makeTriangleMesh();
      const Ray ray{
          Float4{static_cast<Float>(-5), static_cast<Float>(-0.25), static_cast<Float>(-0.25), One<Float>()},
          OneX<Float4>()
      };
      const RayCast rayCast{ray, Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(100)};
      FacetIntersection intersection{};

      const auto distance = mesh->findNearestIntersection(rayCast, nullptr, intersection);

      Assert::AreEqual(static_cast<Float>(100), distance, L"ray parallel to triangle plane should miss", LINE_INFO());
    }

    TEST_METHOD(findNearestIntersectionCubeFromInsideHitsBackWall) {
      // Origin near center, going +z; first wall hit is at z=+0.5. Offset xy from the cube-face
      // triangulation diagonal which Havel rejects.
      auto mesh = makeCubeMesh();
      const Ray ray{
          Float4{static_cast<Float>(0.1), static_cast<Float>(0.2), Zero<Float>(), One<Float>()}, OneZ<Float4>()
      };
      const RayCast rayCast{ray, Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(100)};
      FacetIntersection intersection{};

      const auto distance = mesh->findNearestIntersection(rayCast, nullptr, intersection);

      Assert::AreEqual(
          Half<Float>(), distance, static_cast<Float>(0.001), L"from origin should hit +z wall at distance 0.5",
          LINE_INFO()
      );
    }

    TEST_METHOD(buildPlaneMeshHasTwoFacets) {
      // Mesh::buildPlaneMesh is also a public helper; verify shape.
      auto mesh = Mesh::buildPlaneMesh();
      Assert::AreEqual(ASizeT{2}, mesh->getFaceCount(), L"plane mesh face count", LINE_INFO());
    }

    TEST_METHOD(planeMeshIntersectionWorks) {
      // Plane mesh: 4 vertices forming z=0 quad. After computeStandardMesh: scaled to [-0.5, 0.5]
      // in xy at z=0. Offset xy to avoid the diagonal between the two triangles.
      auto mesh = Mesh::buildPlaneMesh();
      const Ray ray{
          Float4{static_cast<Float>(0.1), static_cast<Float>(0.2), static_cast<Float>(-5), One<Float>()}, OneZ<Float4>()
      };
      const RayCast rayCast{ray, Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(100)};
      FacetIntersection intersection{};

      const auto distance = mesh->findNearestIntersection(rayCast, nullptr, intersection);

      Assert::AreEqual(
          static_cast<Float>(5), distance, static_cast<Float>(0.001), L"plane mesh hit at z=0", LINE_INFO()
      );
    }

    TEST_METHOD(leafBlocksMatchNodeLoop) {
      // A span inside the KD-tree's leafGeometry takes the packed block path, a copy of the same node pointers the
      // single-facet loop. Every sub-range of the cube's single leaf (12 facets: ranges start and end mid-block),
      // each culling mode and each facet of the range as the origin must give the same facet; the distances may
      // differ in the last bits, as the block path's dot products are FMA chains and dotv / dot3v aren't.
      auto mesh = makeCubeMesh();
      mesh->setTreeBalancer(std::make_unique<MedianKDTreeBalancer>());
      const auto& leafGeometry = mesh->getGraph()->leafGeometry;
      Assert::AreEqual(ASizeT{12}, leafGeometry.size(), L"cube is a single leaf", LINE_INFO());
      const auto copiedNodes = PGeometryNodeList(leafGeometry);

      auto generator = std::mt19937{0x5eed1234u};
      auto uniform = std::uniform_real_distribution<Float>(NegativeOne<Float>(), One<Float>());
      std::vector<Ray> rays;
      for (auto i = 0; i < 32; ++i) {
        // from outside towards a point in the cube, and from inside the cube in any direction
        const auto origin = Float4{
            static_cast<Float>(3) * uniform(generator), static_cast<Float>(3) * uniform(generator),
            static_cast<Float>(-3), One<Float>()
        };
        const auto target = Float4{
            Half<Float>() * uniform(generator), Half<Float>() * uniform(generator), Half<Float>() * uniform(generator),
            One<Float>()
        };
        rays.emplace_back(origin, normalize3(target - origin));
        const auto inside = Float4{
            static_cast<Float>(0.4) * uniform(generator), static_cast<Float>(0.4) * uniform(generator),
            static_cast<Float>(0.4) * uniform(generator), One<Float>()
        };
        const auto direction = Float4{uniform(generator), uniform(generator), uniform(generator), Zero<Float>()};
        rays.emplace_back(inside, normalize3(direction));
      }

      // relative to distances of up to about 6
      constexpr auto DistanceTolerance = static_cast<Float>(1e-5);
      auto hits = 0;
      for (const auto culling : {-1, 0, 1}) {
        for (const auto& ray : rays) {
          const RayCast rayCast{ray, cullingOrientationToMask(culling), Size2(0, 0), static_cast<Float>(100)};
          for (auto begin = ASizeT{0}; begin < leafGeometry.size(); ++begin) {
            for (auto end = begin + 1; end <= leafGeometry.size(); ++end) {
              const auto blocks = GeometryNodeSpan(leafGeometry.data() + begin, end - begin);
              const auto nodes = GeometryNodeSpan(copiedNodes.data() + begin, end - begin);
              for (auto origin = begin; origin <= end; ++origin) {
                // origin == end: no origin intersection
                auto originIntersection = FacetIntersection{};
                originIntersection.node = origin < end ? leafGeometry[origin] : nullptr;
                const auto* originPointer = origin < end ? &originIntersection : nullptr;

                auto blockHit = FacetIntersection{};
                auto nodeHit = FacetIntersection{};
                const auto blockDistance = mesh->findNearestIntersection(blocks, rayCast, originPointer, blockHit);
                const auto nodeDistance = mesh->findNearestIntersection(nodes, rayCast, originPointer, nodeHit);
                Assert::AreEqual(nodeDistance, blockDistance, DistanceTolerance, L"nearest distance", LINE_INFO());
                Assert::AreEqual(
                    nodeDistance < rayCast.maxDistance, blockDistance < rayCast.maxDistance, L"nearest hit", LINE_INFO()
                );
                if (nodeDistance < rayCast.maxDistance) {
                  Assert::IsTrue(nodeHit.node == blockHit.node, L"nearest facet", LINE_INFO());
                  assertSameSurface(nodeHit, blockHit);
                  ++hits;
                }

                auto blockAny = FacetIntersection{};
                auto nodeAny = FacetIntersection{};
                const auto blockAnyDistance = mesh->findAnyIntersection(blocks, rayCast, originPointer, blockAny);
                const auto nodeAnyDistance = mesh->findAnyIntersection(nodes, rayCast, originPointer, nodeAny);
                Assert::AreEqual(
                    nodeAnyDistance, blockAnyDistance, DistanceTolerance, L"any-hit distance", LINE_INFO()
                );
                Assert::AreEqual(
                    nodeAnyDistance < rayCast.maxDistance, blockAnyDistance < rayCast.maxDistance, L"any hit",
                    LINE_INFO()
                );
                if (nodeAnyDistance < rayCast.maxDistance) {
                  Assert::IsTrue(nodeAny.node == blockAny.node, L"any-hit facet", LINE_INFO());
                }
              }
            }
          }
        }
      }
      Assert::IsTrue(hits > 1000, L"enough hits to compare", LINE_INFO());
    }

    TEST_METHOD(builtMeshWithTraverserAndBalancerHasKDTree) {
      const auto mesh = Mesh::buildCubeMesh(
          std::make_unique<WideKDTreeTraverser<FacetIntersection>>(), std::make_unique<BruteForceSAHKDTreeBalancer>()
      );
      Assert::IsNotNull(mesh->getGraph(), L"KD-tree built", LINE_INFO());
      Assert::IsNull(makeCubeMesh()->getGraph(), L"no KD-tree without a balancer", LINE_INFO());
    }

    TEST_METHOD(builtMeshIntersectsThroughItsTraverser) {
      auto traverser = std::make_unique<CountingKDTreeTraverser>();
      const auto &counter = *traverser;
      const auto mesh = Mesh::buildCubeMesh(std::move(traverser), std::make_unique<BruteForceSAHKDTreeBalancer>());

      const Ray ray{
          Float4{static_cast<Float>(0.1), static_cast<Float>(0.2), static_cast<Float>(-5), One<Float>()}, OneZ<Float4>()
      };
      const RayCast rayCast{ray, Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(100)};
      FacetIntersection intersection{};
      Assert::AreEqual(
          static_cast<Float>(4.5), mesh->findNearestIntersection(rayCast, nullptr, intersection),
          static_cast<Float>(0.001), L"nearest", LINE_INFO()
      );
      // without culling, any hit may also be the back face
      Assert::IsTrue(mesh->findAnyIntersection(rayCast, nullptr, intersection) < rayCast.maxDistance, L"any",
                     LINE_INFO());
      Assert::AreEqual(2, counter.queries, L"both queries traverse the KD-tree", LINE_INFO());
    }

    TEST_METHOD(kdTreeCubeMatchesBruteForce) {
      const auto bruteForce = makeCubeMesh();
      const auto naiveSAH = Mesh::buildCubeMesh(
          std::make_unique<NaiveKDTreeTraverser<FacetIntersection>>(), std::make_unique<BruteForceSAHKDTreeBalancer>()
      );
      const auto wideSAH = Mesh::buildCubeMesh(
          std::make_unique<WideKDTreeTraverser<FacetIntersection>>(), std::make_unique<BruteForceSAHKDTreeBalancer>()
      );
      const auto wideMedian = Mesh::buildCubeMesh(
          std::make_unique<WideKDTreeTraverser<FacetIntersection>>(), std::make_unique<MedianKDTreeBalancer>()
      );
      for (const auto *mesh : {naiveSAH.get(), wideSAH.get(), wideMedian.get()}) {
        Assert::IsTrue(assertSameIntersections(*bruteForce, *mesh) > 100, L"enough hits to compare", LINE_INFO());
      }
    }

    TEST_METHOD(kdTreePlaneAndTriangleMatchBruteForce) {
      // Rays towards the z = 0 plane from both sides, so the culling modes give hits and misses
      const auto planeBruteForce = Mesh::buildPlaneMesh();
      const auto plane = Mesh::buildPlaneMesh(
          std::make_unique<WideKDTreeTraverser<FacetIntersection>>(), std::make_unique<BruteForceSAHKDTreeBalancer>()
      );
      const auto triangleBruteForce = Mesh::buildTriangleMesh();
      const auto triangle = Mesh::buildTriangleMesh(
          std::make_unique<WideKDTreeTraverser<FacetIntersection>>(), std::make_unique<BruteForceSAHKDTreeBalancer>()
      );
      Assert::IsNotNull(plane->getGraph(), L"plane KD-tree", LINE_INFO());
      Assert::IsNotNull(triangle->getGraph(), L"triangle KD-tree", LINE_INFO());
      const auto pairs = {
          std::pair{planeBruteForce.get(), plane.get()}, std::pair{triangleBruteForce.get(), triangle.get()}
      };
      auto hits = 0;
      for (const auto culling : {-1, 0, 1}) {
        for (const auto side : {NegativeOne<Float>(), One<Float>()}) {
          for (auto i = 0; i < 9; ++i) {
            const auto px = static_cast<Float>(0.3) * static_cast<Float>(i % 3 - 1) + static_cast<Float>(0.05);
            const auto py = static_cast<Float>(0.3) * static_cast<Float>(i / 3 - 1) + static_cast<Float>(0.05);
            const Ray ray{
                Float4{px, py, static_cast<Float>(5) * side, One<Float>()},
                Float4{Zero<Float>(), Zero<Float>(), -side, Zero<Float>()}
            };
            const RayCast rayCast{ray, cullingOrientationToMask(culling), Size2(0, 0), static_cast<Float>(100)};
            for (const auto &[expected, actual] : pairs) {
              auto expectedHit = FacetIntersection{};
              auto actualHit = FacetIntersection{};
              const auto distance = expected->findNearestIntersection(rayCast, nullptr, expectedHit);
              Assert::AreEqual(
                  distance, actual->findNearestIntersection(rayCast, nullptr, actualHit), static_cast<Float>(1e-5),
                  L"nearest distance", LINE_INFO()
              );
              Assert::AreEqual(
                  expected->findAnyIntersection(rayCast, nullptr, expectedHit),
                  actual->findAnyIntersection(rayCast, nullptr, actualHit), static_cast<Float>(1e-5),
                  L"any-hit distance", LINE_INFO()
              );
              hits += distance < rayCast.maxDistance ? 1 : 0;
            }
          }
        }
      }
      Assert::IsTrue(hits > 10, L"enough hits to compare", LINE_INFO());
    }

    TEST_METHOD(setTreeBalancerWithoutTraverserKeepsTestingEveryFacet) {
      // Resources::setMeshTreeBalancer also reaches the built-in meshes, built without a traverser
      const auto bruteForce = makeCubeMesh();
      const auto balanced = makeCubeMesh();
      balanced->setTreeBalancer(std::make_unique<BruteForceSAHKDTreeBalancer>());
      Assert::IsNotNull(balanced->getGraph(), L"KD-tree built", LINE_INFO());
      Assert::IsTrue(assertSameIntersections(*bruteForce, *balanced) > 100, L"enough hits to compare", LINE_INFO());
    }

    TEST_METHOD(loadingRemovesFacetsWithoutArea) {
      // A square of two facets, plus a facet with collinear vertices and one with a repeated vertex. Both share vertices
      // with the square: their zero normals must not reach its smoothed normals.
      TempFile file{".off"};
      {
        std::ofstream off{file.path};
        off << "OFF\n5 4 0\n-1 -1 0\n1 -1 0\n1 1 0\n-1 1 0\n0 -1 0\n";
        off << "3 0 1 2\n3 0 2 3\n3 0 4 1\n3 2 2 3\n";
      }
      const auto mesh = Mesh::loadFromOffFile(file.str(), false, nullptr, nullptr);
      Assert::AreEqual(ASizeT{2}, mesh->getFaceCount(), L"facets without area removed", LINE_INFO());

      const Ray ray{
          Float4{static_cast<Float>(0.2), static_cast<Float>(-0.3), static_cast<Float>(-5), One<Float>()},
          OneZ<Float4>()
      };
      const RayCast rayCast{ray, Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(100)};
      FacetIntersection intersection{};
      const auto distance = mesh->findNearestIntersection(rayCast, nullptr, intersection);

      Assert::AreEqual(static_cast<Float>(5), distance, static_cast<Float>(0.001), L"hits the square", LINE_INFO());
      Assert::AreEqual(
          Zero<Float>(), x(intersection.smoothedNormal), static_cast<Float>(0.001), L"smoothed normal x", LINE_INFO()
      );
      Assert::AreEqual(
          Zero<Float>(), y(intersection.smoothedNormal), static_cast<Float>(0.001), L"smoothed normal y", LINE_INFO()
      );
      Assert::AreEqual(
          One<Float>(), z(intersection.smoothedNormal), static_cast<Float>(0.001), L"smoothed normal z", LINE_INFO()
      );
    }

    TEST_METHOD(loadingVerticesAllAtOnePointGivesAMeshWithoutFaces) {
      // no extent to scale by: the scale was infinite, the facets without numbers weren't found to be without area
      TempFile file{".off"};
      {
        std::ofstream off{file.path};
        off << "OFF\n3 1 0\n2 2 2\n2 2 2\n2 2 2\n3 0 1 2\n";
      }
      const auto mesh = Mesh::loadFromOffFile(file.str(), false, nullptr, nullptr);
      Assert::AreEqual(Zero<ASizeT>(), mesh->getFaceCount(), L"no facet has an area", LINE_INFO());
    }

    TEST_METHOD(loadingAFileThatDoesntReadGivesAMeshWithoutFaces) {
      // a file that ends among its vertices (the loader waited for its next line forever), and a facet of a vertex
      // that isn't there (its corners were read beyond the vertices)
      for (const auto *const text :
           {"OFF\n5 4 0\n-1 -1 0\n1 -1 0\n1 1 0\n", "OFF\n3 1 0\n-1 -1 0\n1 -1 0\n1 1 0\n3 0 1 3\n"}) {
        TempFile file{".off"};
        {
          std::ofstream off{file.path};
          off << text;
        }
        const auto mesh = Mesh::loadFromOffFile(file.str(), false, nullptr, nullptr);
        Assert::AreEqual(ASizeT{0}, mesh->getFaceCount(), L"no faces", LINE_INFO());
        Assert::IsTrue(mesh->getVertices().empty(), L"no vertices", LINE_INFO());
      }
    }

    TEST_METHOD(loadingFlipsTheFacetsWhereAsked) {
      // a square facing +z, written with Windows line ends
      TempFile file{".off"};
      {
        std::ofstream off{file.path, std::ios::binary};
        off << "OFF\r\n4 2 0\r\n-1 -1 0\r\n1 -1 0\r\n1 1 0\r\n-1 1 0\r\n3 0 1 2\r\n3 0 2 3\r\n";
      }
      const Ray ray{
          Float4{static_cast<Float>(0.2), static_cast<Float>(-0.3), static_cast<Float>(-5), One<Float>()},
          OneZ<Float4>()
      };
      const RayCast rayCast{ray, Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(100)};
      for (const auto flipped : {false, true}) {
        const auto mesh = Mesh::loadFromOffFile(file.str(), flipped, nullptr, nullptr);
        Assert::AreEqual(ASizeT{2}, mesh->getFaceCount(), L"both facets", LINE_INFO());
        FacetIntersection intersection{};
        const auto distance = mesh->findNearestIntersection(rayCast, nullptr, intersection);
        Assert::AreEqual(static_cast<Float>(5), distance, static_cast<Float>(0.001), L"hits the square", LINE_INFO());
        Assert::AreEqual(
            flipped ? NegativeOne<Float>() : One<Float>(), z(intersection.surfaceNormal), static_cast<Float>(0.001),
            L"the normal's side", LINE_INFO()
        );
      }
    }

    TEST_METHOD(meshWithATreeKeepsItsPlanesInItsLeavesAlone) {
      TempFile file{".off"};
      writeSphere(file);
      using Wide = WideKDTreeTraverser<FacetIntersection>;
      const auto bruteForce = Mesh::loadFromOffFile(file.str(), false, nullptr, nullptr);
      const auto mesh = loadSphere<Wide, ObjectSAHKDTreeBalancer>(file);

      // tested facet by facet, a mesh keeps the planes per facet
      Assert::AreEqual(SphereFaces * sizeof(FacetNormals), bruteForce->getMemory().planes, L"planes", LINE_INFO());
      Assert::AreEqual(Zero<ASizeT>(), bruteForce->getMemory().leaves, L"no leaves", LINE_INFO());
      const auto memory = mesh->getMemory();
      Assert::AreEqual(Zero<ASizeT>(), memory.planes, L"no planes per facet", LINE_INFO());
      Assert::AreEqual(Zero<ASizeT>(), memory.deformation, L"nothing of the set-up", LINE_INFO());
      Assert::AreEqual(SphereFaces * sizeof(FacetSurface), memory.hits, L"a surface per facet", LINE_INFO());
      Assert::IsTrue(memory.leaves >= SphereFaces * sizeof(FacetNormals), L"the leaves' blocks", LINE_INFO());
      // the facets as indices, a node each, the list of the nodes only where the facets are tested one by one
      Assert::AreEqual(SphereFaces * sizeof(UInt3), memory.facets, L"indices", LINE_INFO());
      Assert::AreEqual(SphereFaces * sizeof(MeshGeometryNode), memory.nodes, L"nodes", LINE_INFO());
      Assert::AreEqual(
          SphereFaces * (sizeof(MeshGeometryNode) + sizeof(GeometryNode *)), bruteForce->getMemory().nodes,
          L"nodes and their list", LINE_INFO()
      );
      Assert::AreEqual(SphereFaces, mesh->getFacets().size(), L"the corners when asked", LINE_INFO());
      Assert::IsTrue(assertSameIntersections(*bruteForce, *mesh) > 100, L"enough hits to compare", LINE_INFO());

      // another tree takes the planes anew, and releases them again
      mesh->setTreeBalancer(std::make_unique<BruteForceSAHKDTreeBalancer>());
      Assert::AreEqual(Zero<ASizeT>(), mesh->getMemory().planes, L"no planes with the new tree", LINE_INFO());
      Assert::IsTrue(mesh->getMemory().leaves > memory.leaves, L"planes split the facets", LINE_INFO());
      Assert::IsTrue(assertSameIntersections(*bruteForce, *mesh) > 100, L"enough hits to compare", LINE_INFO());

      // without a tree it tests facet by facet again
      mesh->setTreeBalancer(nullptr);
      Assert::AreEqual(SphereFaces * sizeof(FacetNormals), mesh->getMemory().planes, L"planes again", LINE_INFO());
      Assert::IsTrue(assertSameIntersections(*bruteForce, *mesh) > 100, L"enough hits to compare", LINE_INFO());

      // a deformed mesh keeps what its normals are computed from
      const auto deformed = loadSphere<Wide, ObjectSAHKDTreeBalancer>(file);
      const auto positions = twisted(bruteForce->getVertices(), static_cast<Float>(0.3));
      deformed->deform(positions);
      bruteForce->deform(positions);
      Assert::IsTrue(deformed->getMemory().deformation > Zero<ASizeT>(), L"kept for the next frame", LINE_INFO());
      Assert::IsTrue(assertSameIntersections(*bruteForce, *deformed) > 100, L"enough hits to compare", LINE_INFO());
      deformed->setTreeBalancer(std::make_unique<BruteForceSAHKDTreeBalancer>());
      Assert::IsTrue(assertSameIntersections(*bruteForce, *deformed) > 100, L"enough hits to compare", LINE_INFO());
    }

    TEST_METHOD(deformedMeshMatchesBruteForce) {
      TempFile file{".off"};
      writeSphere(file);
      const auto bruteForce = Mesh::loadFromOffFile(file.str(), false, nullptr, nullptr);
      const auto rest = bruteForce->getVertices();

      using Wide = WideKDTreeTraverser<FacetIntersection>;
      using Naive = NaiveKDTreeTraverser<FacetIntersection>;
      const auto wide = loadSphere<Wide, ObjectSAHKDTreeBalancer>(file);
      const auto naive = loadSphere<Naive, ObjectSAHKDTreeBalancer>(file);
      const auto splitByPlanes = loadSphere<Wide, BruteForceSAHKDTreeBalancer>(file);
      Assert::AreEqual(SphereFaces, wide->getFaceCount(), L"facets", LINE_INFO());

      auto random = std::mt19937{11};
      auto uniform = std::uniform_real_distribution<Float>(static_cast<Float>(-0.1), static_cast<Float>(0.1));
      for (const auto turn : floatArray({0.1, 0.3, 1.0, 3.0, 0.0})) {
        auto positions = twisted(rest, turn);
        // dents
        for (auto i = ASizeT{0}; i < positions.size(); i += 7) {
          const auto dx = uniform(random), dy = uniform(random), dz = uniform(random);
          positions[i] += Float4(dx, dy, dz, Zero<Float>());
        }
        Assert::IsTrue(bruteForce->deform(positions), L"no tree to build", LINE_INFO());
        for (auto *mesh : {wide.get(), naive.get(), splitByPlanes.get()}) {
          mesh->deform(positions);
          const auto bounding = mesh->getBounding(), expected = bruteForce->getBounding();
          Assert::IsTrue(
              allTrue3((bounding.minimum == expected.minimum) & (bounding.maximum == expected.maximum)), L"bounding",
              LINE_INFO()
          );
          Assert::IsTrue(assertSameIntersections(*bruteForce, *mesh) > 100, L"enough hits to compare", LINE_INFO());
        }
      }
    }

    TEST_METHOD(deformingRefitsTheTreeWhileItIsGoodEnough) {
      TempFile file{".off"};
      writeSphere(file);
      const auto mesh = loadSphere<WideKDTreeTraverser<FacetIntersection>, ObjectSAHKDTreeBalancer>(file);
      const auto rest = mesh->getVertices();
      const auto leaves = mesh->getGraph()->leafGeometry;
      Assert::AreEqual(SphereFaces, leaves.size(), L"each facet in one leaf", LINE_INFO());

      // only so often: a tree built in another form stays worse than a new one, whatever its cost
      for (auto refit = ASizeT{0}; refit < Mesh::MaxRefits; ++refit) {
        Assert::IsTrue(
            mesh->deform(twisted(rest, static_cast<Float>(0.05) * static_cast<Float>(refit % 2))), L"refitted",
            LINE_INFO()
        );
        Assert::IsTrue(leaves == mesh->getGraph()->leafGeometry, L"the same leaves", LINE_INFO());
      }
      Assert::IsFalse(mesh->deform(twisted(rest, static_cast<Float>(0.05))), L"built anew after that", LINE_INFO());
      Assert::IsTrue(mesh->deform(rest), L"refitted again", LINE_INFO());

      // a larger or smaller mesh isn't a worse tree
      auto scaled = rest;
      for (auto &vertex : scaled) {
        vertex *= Float4(static_cast<Float>(10));
      }
      Assert::IsTrue(mesh->deform(scaled), L"scaled up", LINE_INFO());
      Assert::IsTrue(mesh->deform(rest), L"and down", LINE_INFO());

      // facets that shared nodes end up all over the sphere
      auto torn = rest;
      std::ranges::shuffle(torn, std::mt19937{3});
      Assert::IsFalse(mesh->deform(torn), L"torn up, built anew", LINE_INFO());
    }

    TEST_METHOD(deformingBuildsPlaneSplitTreesAnew) {
      TempFile file{".off"};
      writeSphere(file);
      const auto mesh = loadSphere<WideKDTreeTraverser<FacetIntersection>, BruteForceSAHKDTreeBalancer>(file);
      Assert::IsTrue(mesh->getGraph()->leafGeometry.size() > SphereFaces, L"facets in several leaves", LINE_INFO());
      Assert::IsFalse(mesh->deform(mesh->getVertices()), L"built anew", LINE_INFO());
    }

    TEST_METHOD(normalsFollowTheDeformation) {
      TempFile file{".off"};
      writeSphere(file);
      const auto mesh = loadSphere<WideKDTreeTraverser<FacetIntersection>, ObjectSAHKDTreeBalancer>(file);
      const auto rest = mesh->getVertices();
      const auto cast = [&mesh](const Float4 &origin, const Float4 &direction) {
        FacetIntersection hit{};
        const auto distance = mesh->findNearestIntersection(
            RayCast{Ray{origin, direction}, cullingOrientationToMask(-1), Size2(0, 0), static_cast<Float>(100)},
            nullptr, hit
        );
        Assert::IsTrue(distance < static_cast<Float>(100), L"hit", LINE_INFO());
        return hit;
      };
      const auto before = cast(
          Float4(static_cast<Float>(3), static_cast<Float>(0.13), static_cast<Float>(0.11), One<Float>()),
          -OneX<Float4>()
      );

      // a quarter turn about the y axis: +x to -z
      auto turned = rest;
      for (auto &vertex : turned) {
        vertex = Float4(z(vertex), y(vertex), -x(vertex), One<Float>());
      }
      Assert::IsTrue(mesh->deform(turned), L"refitted", LINE_INFO());
      const auto after = cast(
          Float4(static_cast<Float>(0.11), static_cast<Float>(0.13), static_cast<Float>(-3), One<Float>()),
          OneZ<Float4>()
      );
      const auto turn = [](const Float4 &normal) { return Float4(z(normal), y(normal), -x(normal), Zero<Float>()); };
      Assert::AreEqual(facetIndexOf(before), facetIndexOf(after), L"the same facet", LINE_INFO());
      Assert::AreEqual(
          Zero<Float>(), length3(after.msSurfaceNormal - turn(before.msSurfaceNormal)), static_cast<Float>(1e-5),
          L"its normal", LINE_INFO()
      );
      Assert::AreEqual(
          Zero<Float>(), length3(after.smoothedNormal - turn(before.smoothedNormal)), static_cast<Float>(1e-5),
          L"the smoothed one", LINE_INFO()
      );

      Assert::IsTrue(mesh->deform(rest), L"back", LINE_INFO());
      const auto back = cast(
          Float4(static_cast<Float>(3), static_cast<Float>(0.13), static_cast<Float>(0.11), One<Float>()),
          -OneX<Float4>()
      );
      Assert::IsTrue(allTrue3(before.smoothedNormal == back.smoothedNormal), L"as before", LINE_INFO());
    }

    TEST_METHOD(facetsThatLoseTheirAreaCantBeHit) {
      // a square of two facets; the vertex only the second one has moves onto the diagonal and back
      for (const auto withTree : {false, true}) {
        const auto mesh = withTree
            ? Mesh::buildPlaneMesh(
                std::make_unique<WideKDTreeTraverser<FacetIntersection>>(), std::make_unique<ObjectSAHKDTreeBalancer>()
            )
            : Mesh::buildPlaneMesh();
        const auto rest = mesh->getVertices();
        Assert::AreEqual(ASizeT{4}, rest.size(), L"vertices", LINE_INFO());
        const auto hitsAt = [&mesh](const Float4 &corner) {
          const auto origin =
              corner * Float4(static_cast<Float>(0.7), static_cast<Float>(0.7), Zero<Float>(), Zero<Float>())
              + Float4(Zero<Float>(), Zero<Float>(), static_cast<Float>(5), One<Float>());
          const RayCast rayCast{
              Ray{origin, -OneZ<Float4>()}, Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(100)
          };
          FacetIntersection hit{};
          const auto distance = mesh->findNearestIntersection(rayCast, nullptr, hit);
          if (distance < rayCast.maxDistance) {
            Assert::AreEqual(
                One<Float>(), std::abs(z(hit.smoothedNormal)), static_cast<Float>(1e-5), L"a normal along z",
                LINE_INFO()
            );
          }
          return distance < rayCast.maxDistance;
        };
        auto corners = 0;
        for (const auto &corner : rest) {
          corners += hitsAt(corner) ? 1 : 0;
        }
        Assert::AreEqual(4, corners, L"the whole square", LINE_INFO());

        auto lost = 0;
        for (auto moved = ASizeT{0}; moved < rest.size(); ++moved) {
          // onto the middle: if it is a vertex of the diagonal, both facets keep some area
          auto positions = rest;
          positions[moved] = OneW<Float4>();
          mesh->deform(positions);
          lost += hitsAt(rest[moved]) ? 0 : 1;
          const auto across = std::ranges::find_if(rest, [&](const Float4 &other) {
            return dot3(other, rest[moved]) < static_cast<Float>(-0.1);
          });
          Assert::IsTrue(across != rest.end(), L"the corner across", LINE_INFO());
          Assert::IsTrue(hitsAt(*across), L"the other half", LINE_INFO());
        }
        Assert::AreEqual(4, lost, L"no square where its corner was", LINE_INFO());

        mesh->deform(rest);
        for (const auto &corner : rest) {
          Assert::IsTrue(hitsAt(corner), L"whole again", LINE_INFO());
        }
      }
    }

    TEST_METHOD(loftOfADiscAndASquareIsTheirConvexHull) {
      // a disc of radius 0.5 below (16 corners, clockwise: the builder turns it) and a square of half size 1 above
      std::vector<Float2> disc;
      for (auto corner = 0; corner < 16; ++corner) {
        const auto angle = NegativeTwo<Float>() * Pi<Float>() * static_cast<Float>(corner) / static_cast<Float>(16);
        disc.emplace_back(Half<Float>() * std::cos(angle), Half<Float>() * std::sin(angle));
      }
      const std::vector square{
          NegativeOne<Float2>(), Float2(One<Float>(), NegativeOne<Float>()), One<Float2>(),
          Float2(NegativeOne<Float>(), One<Float>())
      };
      const auto mesh = Mesh::buildLoftMesh(
          disc, square, std::make_unique<WideKDTreeTraverser<FacetIntersection>>(),
          std::make_unique<BruteForceSAHKDTreeBalancer>()
      );
      // a side facet per edge of each, the caps' fans
      Assert::AreEqual(ASizeT{16 + 4 + 14 + 2}, mesh->getFaceCount(), L"facets", LINE_INFO());
      const auto bounding = mesh->getBounding();
      Assert::AreEqual(NegativeOne<Float>(), y(bounding.minimum), L"kept its coordinates: the bottom", LINE_INFO());
      Assert::AreEqual(One<Float>(), x(bounding.maximum), L"the square's reach", LINE_INFO());

      // from above, the top cap; from the side a little above halfway, the hull between the radii 0.5 and 1 (the
      // square's side and the disc's corner on the x axis: x = 0.75 + 0.25 y), also along the x axis, in split planes
      // of the KD-tree
      const auto cast = [&mesh](const Float4 &origin, const Float4 &direction, FacetIntersection &hit) {
        return mesh->findNearestIntersection(
            RayCast{Ray{origin, direction}, cullingOrientationToMask(-1), Size2(0, 0), static_cast<Float>(100)},
            nullptr, hit
        );
      };
      FacetIntersection top{};
      Assert::AreEqual(
          Two<Float>(),
          cast(
              Float4(static_cast<Float>(0.3), static_cast<Float>(3), static_cast<Float>(-0.6), One<Float>()),
              -OneY<Float4>(), top
          ),
          static_cast<Float>(1e-5), L"the top", LINE_INFO()
      );
      Assert::AreEqual(One<Float>(), y(top.msSurfaceNormal), static_cast<Float>(1e-6), L"flat, up", LINE_INFO());
      FacetIntersection side{};
      Assert::AreEqual(
          static_cast<Float>(2.225),
          cast(
              Float4(static_cast<Float>(3), static_cast<Float>(0.1), static_cast<Float>(0.05), One<Float>()),
              -OneX<Float4>(), side
          ),
          static_cast<Float>(1e-4), L"the side", LINE_INFO()
      );
      Assert::IsTrue(x(side.msSurfaceNormal) > static_cast<Float>(0.9), L"outward", LINE_INFO());
      FacetIntersection alongAxis{};
      Assert::AreEqual(
          static_cast<Float>(2.25),
          cast(Float4(static_cast<Float>(3), Zero<Float>(), Zero<Float>(), One<Float>()), -OneX<Float4>(), alongAxis),
          static_cast<Float>(1e-4), L"on the axis", LINE_INFO()
      );
      FacetIntersection bottom{};
      Assert::AreEqual(
          One<Float>(),
          cast(
              Float4(static_cast<Float>(0.1), NegativeTwo<Float>(), static_cast<Float>(0.1), One<Float>()),
              OneY<Float4>(), bottom
          ),
          static_cast<Float>(1e-5), L"the bottom", LINE_INFO()
      );
      Assert::AreEqual(
          NegativeOne<Float>(), y(bottom.msSurfaceNormal), static_cast<Float>(1e-6), L"flat, down", LINE_INFO()
      );
      FacetIntersection beside{};
      Assert::AreEqual(
          static_cast<Float>(100),
          cast(
              Float4(static_cast<Float>(3), static_cast<Float>(-0.9), static_cast<Float>(0.9), One<Float>()),
              -OneX<Float4>(), beside
          ),
          L"outside the hull", LINE_INFO()
      );
    }

    TEST_METHOD(loftPlacesItsTopWhereGivenAndAddsSlabs) {
      // two squares of half size 1, the top tilted (y = 1 + 0.5 z), a slab beside the loft from x = 2 to 3
      const std::vector square{
          NegativeOne<Float2>(), Float2(One<Float>(), NegativeOne<Float>()), One<Float2>(),
          Float2(NegativeOne<Float>(), One<Float>())
      };
      const auto tilted = [](const Float2 &point) {
        return Float4(x(point), One<Float>() + Half<Float>() * y(point), y(point), One<Float>());
      };
      const std::vector<std::array<Float4, 8>> slabs{{
          Float4(Two<Float>(), -Half<Float>(), -Half<Float>(), One<Float>()),
          Float4(Two<Float>(), Half<Float>(), -Half<Float>(), One<Float>()),
          Float4(Two<Float>(), Half<Float>(), Half<Float>(), One<Float>()),
          Float4(Two<Float>(), -Half<Float>(), Half<Float>(), One<Float>()),
          Float4(static_cast<Float>(3), -Half<Float>(), -Half<Float>(), One<Float>()),
          Float4(static_cast<Float>(3), Half<Float>(), -Half<Float>(), One<Float>()),
          Float4(static_cast<Float>(3), Half<Float>(), Half<Float>(), One<Float>()),
          Float4(static_cast<Float>(3), -Half<Float>(), Half<Float>(), One<Float>()),
      }};
      const auto mesh = Mesh::buildLoftMesh(
          square, square, std::make_unique<WideKDTreeTraverser<FacetIntersection>>(),
          std::make_unique<BruteForceSAHKDTreeBalancer>(), tilted, slabs
      );
      // the loft's 4 side facets per square edge pair and caps of 2, the slab's 12
      Assert::AreEqual(ASizeT{8 + 4 + 12}, mesh->getFaceCount(), L"facets", LINE_INFO());
      const auto cast = [&mesh](const Float4 &origin, const Float4 &direction, FacetIntersection &hit) {
        return mesh->findNearestIntersection(
            RayCast{Ray{origin, direction}, cullingOrientationToMask(-1), Size2(0, 0), static_cast<Float>(100)},
            nullptr, hit
        );
      };
      // the tilted top: at z = 0.4 it lies at y = 1.2, its normal leaning back along -z
      FacetIntersection top{};
      Assert::AreEqual(
          static_cast<Float>(1.8),
          cast(
              Float4(static_cast<Float>(0.3), static_cast<Float>(3), static_cast<Float>(0.4), One<Float>()),
              -OneY<Float4>(), top
          ),
          static_cast<Float>(1e-5), L"the tilted top", LINE_INFO()
      );
      Assert::AreEqual(
          Zero<Float>(),
          length3(top.msSurfaceNormal - normalize3(Float4(Zero<Float>(), One<Float>(), -Half<Float>(), Zero<Float>()))),
          static_cast<Float>(1e-5), L"its normal", LINE_INFO()
      );
      // the slab from either side: its faces outward
      FacetIntersection outside{};
      Assert::AreEqual(
          One<Float>(),
          cast(
              Float4(static_cast<Float>(4), static_cast<Float>(0.1), static_cast<Float>(0.15), One<Float>()),
              -OneX<Float4>(), outside
          ),
          static_cast<Float>(1e-5), L"the slab's face at x = 3", LINE_INFO()
      );
      Assert::IsTrue(x(outside.msSurfaceNormal) > static_cast<Float>(0.99), L"facing +x", LINE_INFO());
      FacetIntersection below{};
      Assert::AreEqual(
          OneHalf<Float>(),
          cast(
              Float4(static_cast<Float>(2.4), NegativeTwo<Float>(), static_cast<Float>(0.15), One<Float>()),
              OneY<Float4>(), below
          ),
          static_cast<Float>(1e-5), L"its bottom", LINE_INFO()
      );
      Assert::IsTrue(y(below.msSurfaceNormal) < static_cast<Float>(-0.99), L"facing -y", LINE_INFO());
    }

    TEST_METHOD(closedMeshesAreSolids) {
      Assert::IsTrue(makeCubeMesh()->isClosed(), L"the cube", LINE_INFO());
      Assert::IsTrue(makeCubeMesh()->isSolid(), L"the cube bounds a solid", LINE_INFO());
      Assert::IsFalse(Mesh::buildPlaneMesh()->isClosed(), L"a square", LINE_INFO());
      Assert::IsFalse(makeTriangleMesh()->isSolid(), L"a triangle", LINE_INFO());
      // the loft's caps and the slab's faces have points of their own
      Assert::IsTrue(slabsInARow(1)->isClosed(), L"a loft with a slab", LINE_INFO());

      const TempFile file{".off"};
      writeSphere(file);
      Assert::IsTrue(
          (loadSphere<WideKDTreeTraverser<FacetIntersection>, ObjectSAHKDTreeBalancer>(file)->isSolid()),
          L"a loaded sphere", LINE_INFO()
      );

      // a cube without its top
      const TempFile open{".off"};
      {
        std::ofstream off{open.path};
        off << "OFF\n8 10 0\n-1 -1 -1\n-1 -1 1\n1 -1 1\n1 -1 -1\n-1 1 -1\n-1 1 1\n1 1 1\n1 1 -1\n";
        off << "3 0 2 1\n3 2 0 3\n3 0 1 5\n3 5 4 0\n3 1 2 6\n3 6 5 1\n3 2 3 7\n3 7 6 2\n3 3 0 4\n3 4 7 3\n";
      }
      const auto box = Mesh::loadFromOffFile(open.str(), false, nullptr, nullptr);
      Assert::IsFalse(box->isSolid(), L"a box without its top", LINE_INFO());
      SpanList spans;
      box->findSpans(
          rayCast(Float4(Zero<Float>(), Zero<Float>(), static_cast<Float>(-3), One<Float>()), OneZ<Float4>()), spans
      );
      Assert::IsTrue(spans.empty(), L"no spans where it isn't closed", LINE_INFO());
    }

    TEST_METHOD(cubeMeshSpansAreTheBoxs) {
      // the cube spans [-0.5, 0.5]^3: its one span is the box's, from outside and inside, with and without a KD-tree
      const auto box = AxisAlignedBoundingBox(-Half<Float4>(), Half<Float4>());
      const auto withTree = Mesh::buildCubeMesh(
          std::make_unique<WideKDTreeTraverser<FacetIntersection>>(), std::make_unique<ObjectSAHKDTreeBalancer>()
      );
      const auto split = Mesh::buildCubeMesh(
          std::make_unique<WideKDTreeTraverser<FacetIntersection>>(), std::make_unique<BruteForceSAHKDTreeBalancer>()
      );
      const auto bareCube = makeCubeMesh();
      for (const auto *mesh : {bareCube.get(), withTree.get(), split.get()}) {
        for (const auto &ray : cubeRays()) {
          SpanList spans;
          mesh->findSpans(rayCast(ray.origin, ray.direction), spans);
          const auto expected = crossings(ray, box);
          if (!(x(expected) <= y(expected)) || y(expected) <= Zero<Float>()) {
            Assert::IsTrue(spans.empty(), L"no span", LINE_INFO());
            continue;
          }
          Assert::AreEqual(ASizeT{1}, spans.count, L"one span", LINE_INFO());
          const auto &span = *spans.begin();
          if (x(expected) < Zero<Float>()) {
            Assert::IsTrue(span.entry.distance == NegativeInfinity<Float>(), L"entered behind", LINE_INFO());
          } else {
            Assert::AreEqual(x(expected), span.entry.distance, static_cast<Float>(1e-5), L"entry", LINE_INFO());
          }
          Assert::AreEqual(y(expected), span.exit.distance, static_cast<Float>(1e-5), L"exit", LINE_INFO());
          Assert::IsTrue(spans.knownUntil == Infinity<Float>(), L"all known", LINE_INFO());

          // the hit at a bound is the nearest hit there
          const auto &bound = span.entry.distance >= Zero<Float>() ? span.entry : span.exit;
          FacetIntersection atBound{};
          mesh->spanIntersection(rayCast(ray.origin, ray.direction), bound, atBound);
          const auto nearest = nearestHit(*mesh, rayCast(ray.origin, ray.direction));
          assertDirection(nearest.msSurfaceNormal, atBound.msSurfaceNormal, L"normal");
          assertDirection(nearest.msVertex, atBound.msVertex, L"point");
        }
      }
    }

    TEST_METHOD(spansCountAnEdgeTheirFacetsShareOnce) {
      // straight through the diagonals of the front and the back face, each split into two facets there: right in the
      // middle, the Havel test lets the ray pass between the front's (as the mesh's nearest test does)
      const auto mesh = Mesh::buildCubeMesh(
          std::make_unique<WideKDTreeTraverser<FacetIntersection>>(), std::make_unique<BruteForceSAHKDTreeBalancer>()
      );
      for (const auto &origin : {Float4(Zero<Float>(), Zero<Float>(), static_cast<Float>(3), One<Float>()),
                                 Float4(static_cast<Float>(0.25), static_cast<Float>(0.25), static_cast<Float>(3),
                                        One<Float>())}) {
        SpanList spans;
        mesh->findSpans(rayCast(origin, -OneZ<Float4>()), spans);
        Assert::AreEqual(ASizeT{1}, spans.count, L"one span", LINE_INFO());
        Assert::AreEqual(static_cast<Float>(2.5), spans.begin()->entry.distance, static_cast<Float>(1e-5), L"entry",
                         LINE_INFO());
        Assert::AreEqual(static_cast<Float>(3.5), spans.begin()->exit.distance, static_cast<Float>(1e-5), L"exit",
                         LINE_INFO());
      }
      // along an edge of the cube's front face: grazing it enters and leaves at once, the cube itself is behind
      SpanList grazing;
      mesh->findSpans(
          rayCast(Float4(Half<Float>(), static_cast<Float>(-3), Half<Float>(), One<Float>()), OneY<Float4>()), grazing
      );
      for (const auto &span : grazing) {
        Assert::IsTrue(span.exit.distance - span.entry.distance <= One<Float>() + static_cast<Float>(1e-5),
                       L"no longer than the edge", LINE_INFO());
      }
    }

    TEST_METHOD(spansThroughEdgesFarAwayCrossThemOnce) {
      // the cube seen from 10^4 times its size, the rays aimed at points of its faces' diagonals and edges, where two
      // facets meet: there the facet block test's coordinates are off by up to 1e-3, so a fixed slack let rays pass
      // between the facets or count both
      const auto withTree = Mesh::buildCubeMesh(
          std::make_unique<WideKDTreeTraverser<FacetIntersection>>(), std::make_unique<ObjectSAHKDTreeBalancer>()
      );
      const auto bareCube = makeCubeMesh();
      const auto half = Half<Float>();
      // the corners' pairs of each face's diagonals and of the cube's edges along x
      const std::vector<std::pair<Float4, Float4>> lines{
          {Float4(-half, -half, half, One<Float>()), Float4(half, half, half, One<Float>())},
          {Float4(half, -half, half, One<Float>()), Float4(-half, half, half, One<Float>())},
          {Float4(-half, -half, -half, One<Float>()), Float4(half, half, -half, One<Float>())},
          {Float4(half, -half, -half, One<Float>()), Float4(-half, half, -half, One<Float>())},
          {Float4(half, -half, -half, One<Float>()), Float4(half, half, half, One<Float>())},
          {Float4(half, half, -half, One<Float>()), Float4(half, -half, half, One<Float>())},
          {Float4(-half, -half, -half, One<Float>()), Float4(-half, half, half, One<Float>())},
          {Float4(-half, half, -half, One<Float>()), Float4(-half, -half, half, One<Float>())},
          {Float4(-half, half, -half, One<Float>()), Float4(half, half, half, One<Float>())},
          {Float4(half, half, -half, One<Float>()), Float4(-half, half, half, One<Float>())},
          {Float4(-half, -half, -half, One<Float>()), Float4(half, -half, half, One<Float>())},
          {Float4(half, -half, -half, One<Float>()), Float4(-half, -half, half, One<Float>())},
          {Float4(-half, half, half, One<Float>()), Float4(half, half, half, One<Float>())},
          {Float4(-half, -half, -half, One<Float>()), Float4(half, -half, -half, One<Float>())}
      };
      const auto distant = static_cast<Float>(1e4);
      auto checked = 0;
      for (const auto *mesh : {bareCube.get(), withTree.get()}) {
        auto sample = 0;
        for (const auto &[from, to] : lines) {
          for (auto step = 1; step < 8; ++step) {
            const auto target = from + (to - from) * Float4(static_cast<Float>(step) / static_cast<Float>(8));
            // directions spread over the sphere (multiples of irrational numbers)
            ++sample;
            const auto cosine = Two<Float>() * std::fmod(static_cast<Float>(0.6180340) * static_cast<Float>(sample),
                                                         One<Float>()) - One<Float>();
            const auto angle = Two<Float>() * Pi<Float>()
                               * std::fmod(static_cast<Float>(0.7548777) * static_cast<Float>(sample), One<Float>());
            const auto sine = std::sqrt(One<Float>() - cosine * cosine);
            const auto direction = Float4(sine * std::cos(angle), sine * std::sin(angle), cosine, Zero<Float>());
            const auto origin = target - direction * Float4(distant);
            // the box's crossings in double precision
            auto entry = -std::numeric_limits<double>::infinity();
            auto exit = std::numeric_limits<double>::infinity();
            for (auto axis = 0; axis < 3; ++axis) {
              const auto o = static_cast<double>(axis == 0 ? x(origin) : axis == 1 ? y(origin) : z(origin));
              const auto d = static_cast<double>(axis == 0 ? x(direction) : axis == 1 ? y(direction) : z(direction));
              const auto low = (-0.5 - o) / d, high = (0.5 - o) / d;
              entry = std::max(entry, std::min(low, high));
              exit = std::min(exit, std::max(low, high));
            }
            if (exit - entry < 1e-2) {
              continue; // grazing an edge or a corner: none or one span
            }
            SpanList spans;
            mesh->findSpans(
                RayCast(Ray(origin, direction), cullingOrientationToMask(-1), Zero<Size2>(), Infinity<Float>()), spans
            );
            Assert::AreEqual(ASizeT{1}, spans.count, L"one span", LINE_INFO());
            Assert::AreEqual(entry, static_cast<double>(spans.begin()->entry.distance), 1e-2, L"entry", LINE_INFO());
            Assert::AreEqual(exit, static_cast<double>(spans.begin()->exit.distance), 1e-2, L"exit", LINE_INFO());
            ++checked;
          }
        }
      }
      Assert::IsTrue(checked > 150, L"most rays cross the cube", LINE_INFO());
    }

    TEST_METHOD(twoShellsEnteredThroughOneFaceAreEnteredTwice) {
      // a square prism (x and z from -0.25 to 0.25) and a slab that begins in the prism's side at x = -0.25, both
      // facing the ray there: taken as one entry, the two exits behind it left the ray inside before the mesh
      const auto quarter = static_cast<Float>(0.25);
      const std::vector square{Float2(-quarter), Float2(quarter, -quarter), Float2(quarter), Float2(-quarter, quarter)};
      const auto low = -quarter, high = quarter;
      const std::vector<std::array<Float4, 8>> slab{{
          Float4(low, low, low, One<Float>()), Float4(One<Float>(), low, low, One<Float>()),
          Float4(One<Float>(), high, low, One<Float>()), Float4(low, high, low, One<Float>()),
          Float4(low, low, high, One<Float>()), Float4(One<Float>(), low, high, One<Float>()),
          Float4(One<Float>(), high, high, One<Float>()), Float4(low, high, high, One<Float>())
      }};
      for (const auto splits : {false, true}) {
        auto balancer = splits ? std::unique_ptr<KDTreeBalancer>(std::make_unique<BruteForceSAHKDTreeBalancer>())
                               : std::unique_ptr<KDTreeBalancer>(std::make_unique<ObjectSAHKDTreeBalancer>());
        const auto mesh = Mesh::buildLoftMesh(
            square, square, std::make_unique<WideKDTreeTraverser<FacetIntersection>>(), std::move(balancer), nullptr,
            slab
        );
        Assert::IsTrue(mesh->isSolid(), L"closed", LINE_INFO());
        SpanList spans;
        mesh->findSpans(
            rayCast(Float4(static_cast<Float>(-3), static_cast<Float>(0.1), static_cast<Float>(0.05), One<Float>()),
                    OneX<Float4>()),
            spans
        );
        Assert::AreEqual(ASizeT{1}, spans.count, L"one span through both", LINE_INFO());
        Assert::AreEqual(static_cast<Float>(2.75), spans.begin()->entry.distance, static_cast<Float>(1e-5), L"entry",
                         LINE_INFO());
        Assert::AreEqual(static_cast<Float>(4), spans.begin()->exit.distance, static_cast<Float>(1e-5), L"exit",
                         LINE_INFO());
      }
    }

    TEST_METHOD(spansCountWhereTheMeshPassesThroughItselfOnce) {
      // a square prism (x and z from -0.25 to 0.25) and a slab through its side (x from 0 to 1), both closed: the line
      // along x enters the prism, then the slab inside it, leaves the prism inside the slab, then the slab
      const auto quarter = static_cast<Float>(0.25);
      const std::vector square{Float2(-quarter), Float2(quarter, -quarter), Float2(quarter), Float2(-quarter, quarter)};
      const auto low = -quarter, high = quarter;
      const std::vector<std::array<Float4, 8>> slab{{
          Float4(Zero<Float>(), low, low, One<Float>()), Float4(One<Float>(), low, low, One<Float>()),
          Float4(One<Float>(), high, low, One<Float>()), Float4(Zero<Float>(), high, low, One<Float>()),
          Float4(Zero<Float>(), low, high, One<Float>()), Float4(One<Float>(), low, high, One<Float>()),
          Float4(One<Float>(), high, high, One<Float>()), Float4(Zero<Float>(), high, high, One<Float>())
      }};
      const auto mesh = Mesh::buildLoftMesh(
          square, square, std::make_unique<WideKDTreeTraverser<FacetIntersection>>(),
          std::make_unique<ObjectSAHKDTreeBalancer>(), nullptr, slab
      );
      Assert::IsTrue(mesh->isSolid(), L"closed", LINE_INFO());
      const auto y0 = static_cast<Float>(0.1), z0 = static_cast<Float>(0.05);
      SpanList spans;
      mesh->findSpans(rayCast(Float4(static_cast<Float>(-3), y0, z0, One<Float>()), OneX<Float4>()), spans);
      Assert::AreEqual(ASizeT{1}, spans.count, L"one span through both", LINE_INFO());
      Assert::AreEqual(static_cast<Float>(2.75), spans.begin()->entry.distance, static_cast<Float>(1e-5), L"entry",
                       LINE_INFO());
      Assert::AreEqual(static_cast<Float>(4), spans.begin()->exit.distance, static_cast<Float>(1e-5), L"exit",
                       LINE_INFO());
      // from where they overlap
      SpanList inside;
      mesh->findSpans(rayCast(Float4(static_cast<Float>(0.1), y0, z0, One<Float>()), OneX<Float4>()), inside);
      Assert::AreEqual(ASizeT{1}, inside.count, L"one span from inside", LINE_INFO());
      Assert::IsTrue(inside.begin()->entry.distance == NegativeInfinity<Float>(), L"entered behind", LINE_INFO());
      Assert::AreEqual(static_cast<Float>(0.9), inside.begin()->exit.distance, static_cast<Float>(1e-5), L"exit",
                       LINE_INFO());

      // a cube turned inside out (its facets facing in) is closed, but no solid's inside: the winding number is -1
      // there, from outside and from inside
      const TempFile file{".off"};
      {
        std::ofstream off{file.path};
        off << "OFF\n8 12 0\n-1 -1 -1\n-1 -1 1\n1 -1 1\n1 -1 -1\n-1 1 -1\n-1 1 1\n1 1 1\n1 1 -1\n";
        off << "3 0 1 2\n3 2 3 0\n3 0 5 1\n3 5 0 4\n3 1 6 2\n3 6 1 5\n3 2 7 3\n3 7 2 6\n3 3 4 0\n3 4 3 7\n";
        off << "3 4 6 5\n3 6 4 7\n";
      }
      const auto inverted = Mesh::loadFromOffFile(file.str(), false, nullptr, nullptr);
      Assert::IsTrue(inverted->isClosed(), L"the inverted cube is closed", LINE_INFO());
      for (const auto &origin :
           {Float4(static_cast<Float>(-3), y0, z0, One<Float>()), Float4(y0, y0, z0, One<Float>())}) {
        SpanList none;
        inverted->findSpans(rayCast(origin, OneX<Float4>()), none);
        Assert::IsTrue(none.empty(), L"no span", LINE_INFO());
      }
    }

    TEST_METHOD(spansFromAFacetStartWhereTheRayGoes) {
      const TempFile file{".off"};
      writeSphere(file);
      const auto sphere = loadSphere<WideKDTreeTraverser<FacetIntersection>, ObjectSAHKDTreeBalancer>(file);
      const auto origin =
          Float4(static_cast<Float>(0.1), static_cast<Float>(0.05), static_cast<Float>(-3), One<Float>());
      const auto hit = nearestHit(*sphere, rayCast(origin, OneZ<Float4>()));

      // on into the sphere: the span began behind, at the hit
      SpanList inwards;
      sphere->findSpans(rayCastFromHit(hit, OneZ<Float4>()), inwards);
      Assert::AreEqual(ASizeT{1}, inwards.count, L"one span", LINE_INFO());
      Assert::IsTrue(inwards.begin()->entry.distance == NegativeInfinity<Float>(), L"entered behind", LINE_INFO());
      Assert::IsTrue(inwards.begin()->exit.distance > Half<Float>(), L"leaves across", LINE_INFO());

      // back out: no span, its own facet left out
      SpanList outwards;
      sphere->findSpans(rayCastFromHit(hit, -OneZ<Float4>()), outwards);
      Assert::IsTrue(outwards.empty(), L"outside", LINE_INFO());

      // the solid's first span bounds are its nearest hits, also from where they hit it on
      const auto split = loadSphere<WideKDTreeTraverser<FacetIntersection>, BruteForceSAHKDTreeBalancer>(file);
      const auto bare = Mesh::loadFromOffFile(file.str(), false, nullptr, nullptr);
      for (const auto *mesh : {sphere.get(), split.get(), bare.get()}) {
        for (const auto &ray : cubeRays()) {
          for (const auto culling : {-1, 0, 1}) {
            const auto cast = culling == 0 ? rayCast(ray.origin, ray.direction)
                                           : culledRayCast(ray.origin, ray.direction, culling);
            const auto distance = nearestDistance(*mesh, cast);
            Assert::AreEqual(distance, firstSeenSpanBound(*mesh, cast), static_cast<Float>(1e-5), L"first bound",
                             LINE_INFO());
            if (distance < cast.maxDistance) {
              // the nearest test may meet the facet beside its own right at the start, where the spans see the same
              // crossing of the surface
              const auto from = rayCastFromHit(nearestHit(*mesh, cast), ray.direction, culling);
              if (const auto next = nearestDistance(*mesh, from); next > static_cast<Float>(1e-4)) {
                Assert::AreEqual(next, firstSeenSpanBound(*mesh, from), static_cast<Float>(1e-5), L"from the hit on",
                                 LINE_INFO());
              }
            }
          }
        }
      }
    }

    TEST_METHOD(spansBeyondTheCrossingsAreFoundByLookingAgain) {
      // a loft at the origin and 40 cubes in a row along x: 82 crossings, more than fit
      const auto mesh = slabsInARow(40);
      const auto origin =
          Float4(static_cast<Float>(-5), static_cast<Float>(0.1), static_cast<Float>(0.05), One<Float>());
      SpanList spans;
      mesh->findSpans(rayCast(origin, OneX<Float4>(), static_cast<Float>(1000)), spans);
      Assert::AreEqual(SpanList::Capacity, spans.count, L"as many spans as fit", LINE_INFO());
      Assert::IsTrue(spans.knownUntil < Infinity<Float>(), L"known only so far", LINE_INFO());
      Assert::AreEqual(static_cast<Float>(4.75), spans.begin()->entry.distance, static_cast<Float>(1e-5), L"the loft",
                       LINE_INFO());

      // on from there: the cubes beyond
      const auto from = spans.knownUntil;
      SpanList beyond;
      mesh->findSpans(
          rayCast(origin + Float4(from) * OneX<Float4>(), OneX<Float4>(), static_cast<Float>(1000)), beyond
      );
      Assert::IsFalse(beyond.empty(), L"more spans", LINE_INFO());
      Assert::IsTrue(from + beyond.begin()->exit.distance > (spans.end() - 1)->exit.distance, L"after those",
                     LINE_INFO());

      // a CSG node looks on as far: the cubes beyond x = 77, the first of them at 78
      const auto cut = CSGNode(
          CSGOperation::Intersection, CSGOperand(mesh.get()),
          CSGOperand(std::make_unique<Box>(
              Float4(static_cast<Float>(77), NegativeOne<Float>(), NegativeOne<Float>(), One<Float>()),
              Float4(static_cast<Float>(90), One<Float>(), One<Float>(), One<Float>())
          ))
      );
      Assert::AreEqual(
          static_cast<Float>(83), nearestDistance(cut, rayCast(origin, OneX<Float4>(), static_cast<Float>(1000))),
          static_cast<Float>(1e-4), L"through the CSG node", LINE_INFO()
      );
    }

    // A ray down the z axis onto the point (x, y) of the plane z = 0, from 5 above
    static RayCast downAt(const double x, const double y) {
      return RayCast{
          Ray{Float4{static_cast<Float>(x), static_cast<Float>(y), static_cast<Float>(5), One<Float>()},
              -OneZ<Float4>()},
          Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(100)
      };
    }

    static void writeText(const TempFile &file, const std::string &text) {
      std::ofstream out{file.path};
      out << text;
    }

    static void assertNear(const double expected, const Float actual, const wchar_t *const what) {
      Assert::AreEqual(static_cast<Float>(expected), actual, static_cast<Float>(1e-4), what, LINE_INFO());
    }

    TEST_METHOD(objFileGivesTextureCoordinatesNormalsAndMaterials) {
      // a square of two facets (it loads at half its size: -0.5 to 0.5), the second one's normals tilted towards +x
      TempFile file{".obj"};
      TempFile library{".mtl"};
      writeText(
          file, "mtllib " + library.path.filename().string()
                    + "\nv -1 -1 0\nv 1 -1 0\nv 1 1 0\nv -1 1 0\nvt 0 0\nvt 1 0\nvt 1 1\nvt 0 1\nvn 0 0 1\nvn 2 0 2\n"
                      "usemtl front\nf 1/1/1 2/2/1 3/3/1\nusemtl side\nf 1/1/2 3/3/2 4/4/2\n"
      );
      writeText(library, "newmtl side\nKd 1 0 0\nnewmtl front\nKd 0 1 0\nmap_Kd front.png\n");
      const auto mesh = Mesh::loadFromObjFile(file.str(), nullptr, nullptr);
      Assert::AreEqual(ASizeT{2}, mesh->getFaceCount(), L"both facets", LINE_INFO());

      const auto &materials = mesh->getMaterials();
      Assert::AreEqual(ASizeT{2}, materials.size(), L"its two materials", LINE_INFO());
      Assert::AreEqual(std::string("front"), materials[0].name, L"in the order the facets name them", LINE_INFO());
      Assert::AreEqual(std::string("front.png"), materials[0].diffuseTexture, L"as the library describes", LINE_INFO());
      Assert::AreEqual(std::string("side"), materials[1].name, L"the second", LINE_INFO());
      assertNear(1, x(materials[1].diffuse), L"its colour");
      assertNear(0, y(materials[1].diffuse), L"its colour");

      FacetIntersection first{};
      assertNear(5, mesh->findNearestIntersection(downAt(0.25, -0.25), nullptr, first), L"hits the first facet");
      Assert::AreEqual(One<UInt_32>(), first.material, L"the first facet's material", LINE_INFO());
      assertNear(0.75, x(first.texCoords), L"u from the file");
      assertNear(0.25, y(first.texCoords), L"v from the file");
      assertNear(0, x(first.smoothedNormal), L"the file's normal");
      assertNear(1, z(first.smoothedNormal), L"the file's normal");

      FacetIntersection second{};
      assertNear(5, mesh->findAnyIntersection(downAt(-0.25, 0.25), nullptr, second), L"hits the second facet");
      Assert::AreEqual(Two<UInt_32>(), second.material, L"the second facet's material, any hit too", LINE_INFO());
      assertNear(0.25, x(second.texCoords), L"u from the file");
      assertNear(0.75, y(second.texCoords), L"v from the file");
      assertNear(std::sqrt(0.5), x(second.smoothedNormal), L"the file's normal, of length 1");
      assertNear(std::sqrt(0.5), z(second.smoothedNormal), L"the file's normal, of length 1");
      assertNear(1, z(second.surfaceNormal), L"the facet's own normal stays");
    }

    TEST_METHOD(objFileWithoutMaterialsLeavesTheHitsMaterialAlone) {
      TempFile file{".obj"};
      writeText(file, "v -1 -1 0\nv 1 -1 0\nv 1 1 0\nf 1 2 3\n");
      const auto mesh = Mesh::loadFromObjFile(file.str(), nullptr, nullptr);
      Assert::AreEqual(ASizeT{1}, mesh->getFaceCount(), L"one facet", LINE_INFO());
      Assert::IsTrue(mesh->getMaterials().empty(), L"no materials", LINE_INFO());
      FacetIntersection intersection{};
      intersection.material = 5;
      assertNear(5, mesh->findNearestIntersection(downAt(0.25, -0.25), nullptr, intersection), L"hits the facet");
      Assert::AreEqual(UInt_32{5}, intersection.material, L"as its object set it", LINE_INFO());
    }

    TEST_METHOD(objFileMissAfterAHitKeepsTheHitsMaterial) {
      TempFile file{".obj"};
      writeText(file, "v -1 -1 0\nv 1 -1 0\nv 1 1 0\nusemtl only\nf 1 2 3\n");
      const auto mesh = Mesh::loadFromObjFile(file.str(), nullptr, nullptr);
      FacetIntersection intersection{};
      intersection.material = 7;
      const auto rayCast = downAt(-0.25, 0.25);
      Assert::AreEqual(
          rayCast.maxDistance, mesh->findNearestIntersection(rayCast, nullptr, intersection), L"beside the facet",
          LINE_INFO()
      );
      Assert::AreEqual(UInt_32{7}, intersection.material, L"a miss leaves the intersection alone", LINE_INFO());
    }

    TEST_METHOD(objFileMaterialWithoutDescriptionHasTheDefaults) {
      // a library that isn't there, and a material the library that is there doesn't describe
      TempFile file{".obj"};
      TempFile library{".mtl"};
      writeText(
          file, "mtllib missing.mtl\nmtllib " + library.path.filename().string()
                    + "\nv -1 -1 0\nv 1 -1 0\nv 1 1 0\nv -1 1 0\nusemtl unknown\nf 1 2 3\nusemtl known\nf 1 3 4\n"
      );
      writeText(library, "newmtl known\nKd 0 0 1\n");
      const auto mesh = Mesh::loadFromObjFile(file.str(), nullptr, nullptr);
      const auto &materials = mesh->getMaterials();
      Assert::AreEqual(ASizeT{2}, materials.size(), L"both materials", LINE_INFO());
      Assert::AreEqual(std::string("unknown"), materials[0].name, L"its name", LINE_INFO());
      assertNear(0.8, x(materials[0].diffuse), L"the default grey");
      assertNear(0, x(materials[1].diffuse), L"the described one");
      assertNear(1, z(materials[1].diffuse), L"the described one");
    }

    TEST_METHOD(objFileTurnsFacetsAroundWhoseNormalsPointTheOtherWay) {
      // the corners clockwise seen from +z, where the normals point
      TempFile file{".obj"};
      writeText(file, "v -1 -1 0\nv 1 -1 0\nv 1 1 0\nvt 0 0\nvt 1 0\nvt 1 1\nvn 0 0 1\nf 1/1/1 3/3/1 2/2/1\n");
      const auto mesh = Mesh::loadFromObjFile(file.str(), nullptr, nullptr);
      FacetIntersection intersection{};
      assertNear(5, mesh->findNearestIntersection(downAt(0.25, -0.25), nullptr, intersection), L"hits the facet");
      assertNear(1, z(intersection.surfaceNormal), L"the facet faces where its normals point");
      assertNear(1, z(intersection.smoothedNormal), L"the file's normal");
      assertNear(0.75, x(intersection.texCoords), L"its texture coordinates turn with it");
      assertNear(0.25, y(intersection.texCoords), L"its texture coordinates turn with it");
    }

    TEST_METHOD(objFileNormalsThatAreTooLongAreComputedAnew) {
      // 1e30 is a number, its square isn't
      TempFile file{".obj"};
      writeText(file, "v -1 -1 0\nv 1 -1 0\nv 1 1 0\nvn 0 0 1e30\nvn 0 0 1\nf 1//1 2//2 3//2\n");
      const auto mesh = Mesh::loadFromObjFile(file.str(), nullptr, nullptr);
      FacetIntersection intersection{};
      assertNear(5, mesh->findNearestIntersection(downAt(0.25, -0.25), nullptr, intersection), L"hits the facet");
      assertNear(1, z(intersection.smoothedNormal), L"the facet's own normal");
    }

    TEST_METHOD(objFileWithoutNormalsSmoothsWithinSmoothingGroups) {
      // a ridge along y: two facets facing (1, 0, 2) and (-1, 0, 2), their normals 27 degrees from the ridge's (a
      // vertex's normal counts within 45 degrees of its facet's, as for every mesh)
      const std::string ridge = "v 0 -1 0\nv 0 1 0\nv 1 0 -0.5\nv -1 0 -0.5\n";
      const auto flatX = std::sqrt(0.2);
      const auto normalAt = [&ridge](const std::string &faces) {
        TempFile file{".obj"};
        writeText(file, ridge + faces);
        const auto mesh = Mesh::loadFromObjFile(file.str(), nullptr, nullptr);
        Assert::AreEqual(ASizeT{2}, mesh->getFaceCount(), L"both facets", LINE_INFO());
        FacetIntersection intersection{};
        const auto distance = mesh->findNearestIntersection(downAt(0.3, 0), nullptr, intersection);
        Assert::IsTrue(distance < static_cast<Float>(100), L"hits the right facet", LINE_INFO());
        return intersection;
      };

      const auto flat = normalAt("f 1 3 2\nf 1 2 4\n");
      assertNear(flatX, x(flat.smoothedNormal), L"no group: the facet's own normal");
      assertNear(flatX, x(flat.surfaceNormal), L"the facet's normal");

      const auto smooth = normalAt("s 1\nf 1 3 2\nf 1 2 4\n");
      Assert::IsTrue(
          x(smooth.smoothedNormal) < static_cast<Float>(0.35) && x(smooth.smoothedNormal) > static_cast<Float>(0.02),
          L"one group: smoothed towards the ridge's normal", LINE_INFO()
      );
      assertNear(flatX, x(smooth.surfaceNormal), L"the facet's normal stays");

      const auto apart = normalAt("s 1\nf 1 3 2\ns 2\nf 1 2 4\n");
      assertNear(flatX, x(apart.smoothedNormal), L"two groups: not smoothed across the ridge");

      const auto off = normalAt("s 1\ns off\nf 1 3 2\nf 1 2 4\n");
      assertNear(flatX, x(off.smoothedNormal), L"s off: flat again");
    }

    TEST_METHOD(objFileKeepsWhatItTellsPerFacetWhereFacetsWithoutAreaGo) {
      // a facet of collinear corners first, with a material and texture coordinates of its own
      TempFile file{".obj"};
      writeText(
          file, "v -1 -1 0\nv 1 -1 0\nv 1 1 0\nv 0 -1 0\nvt 0.5 0.5\nvt 0 0\nvt 1 0\nvt 1 1\n"
                "usemtl gone\nf 1/1 4/1 2/1\nusemtl kept\nf 1/2 2/3 3/4\n"
      );
      const auto mesh = Mesh::loadFromObjFile(file.str(), nullptr, nullptr);
      Assert::AreEqual(ASizeT{1}, mesh->getFaceCount(), L"the facet without area is gone", LINE_INFO());
      Assert::AreEqual(ASizeT{2}, mesh->getMaterials().size(), L"its material is still the file's first", LINE_INFO());
      FacetIntersection intersection{};
      assertNear(5, mesh->findNearestIntersection(downAt(0.25, -0.25), nullptr, intersection), L"hits the facet");
      Assert::AreEqual(Two<UInt_32>(), intersection.material, L"the remaining facet's material", LINE_INFO());
      assertNear(0.75, x(intersection.texCoords), L"the remaining facet's texture coordinates");
      assertNear(0.25, y(intersection.texCoords), L"the remaining facet's texture coordinates");
    }

    TEST_METHOD(objFileThroughAKDTreeNamesTheSameMaterials) {
      // a strip of 64 squares along x, each of a material of its own (two facets)
      TempFile file{".obj"};
      std::string text;
      for (auto square = 0; square <= 64; ++square) {
        text += "v " + std::to_string(square) + " 0 0\nv " + std::to_string(square) + " 1 0\n";
      }
      for (auto square = 0; square < 64; ++square) {
        const auto v = 2 * square + 1;
        text += "usemtl m" + std::to_string(square) + "\nf " + std::to_string(v) + ' ' + std::to_string(v + 2) + ' '
            + std::to_string(v + 3) + ' ' + std::to_string(v + 1) + '\n';
      }
      writeText(file, text);
      const auto bruteForce = Mesh::loadFromObjFile(file.str(), nullptr, nullptr);
      const auto balanced = Mesh::loadFromObjFile(
          file.str(), std::make_unique<WideKDTreeTraverser<FacetIntersection>>(),
          std::make_unique<ObjectSAHKDTreeBalancer>()
      );
      Assert::AreEqual(ASizeT{128}, balanced->getFaceCount(), L"two facets per square", LINE_INFO());
      Assert::IsNotNull(balanced->getGraph(), L"KD-tree built", LINE_INFO());
      // the strip is 64 by 1, loaded with its width as 1: from -32 to 32 along x
      for (auto square = 0; square < 64; ++square) {
        const auto rayCast = downAt(square - 32 + 0.3, 0.2);
        FacetIntersection expected{};
        FacetIntersection actual{};
        assertNear(5, bruteForce->findNearestIntersection(rayCast, nullptr, expected), L"hits the strip");
        assertNear(5, balanced->findNearestIntersection(rayCast, nullptr, actual), L"hits the strip");
        Assert::AreEqual(static_cast<UInt_32>(square + 1), expected.material, L"the square's material", LINE_INFO());
        Assert::AreEqual(expected.material, actual.material, L"through the tree too", LINE_INFO());
        FacetIntersection any{};
        assertNear(5, balanced->findAnyIntersection(rayCast, nullptr, any), L"any hit");
        Assert::AreEqual(expected.material, any.material, L"any hit through the tree", LINE_INFO());
      }
    }

    // An OBJ text as a mesh: its facets tested one by one, or through a KD-tree as Resources builds it
    static std::unique_ptr<Mesh> meshOfObj(const std::string &text, const bool withTree) {
      TempFile file{".obj"};
      writeText(file, text);
      return withTree
                 ? Mesh::loadFromObjFile(
                       file.str(), std::make_unique<WideKDTreeTraverser<FacetIntersection>>(),
                       std::make_unique<ObjectSAHKDTreeBalancer>()
                   )
                 : Mesh::loadFromObjFile(file.str(), nullptr, nullptr);
    }

    // A square of two facets in the material "leaf" (it loads from -0.5 to 0.5, u along x and v along y, both from 0
    // to 1), and with the wall a second one in the material "wall" behind it (the leaf then at z = 0.5, the wall at
    // z = -0.5)
    static std::string leafSquare(const bool withWall) {
      return std::string{"v -1 -1 1\nv 1 -1 1\nv 1 1 1\nv -1 1 1\nv -1 -1 -1\nv 1 -1 -1\nv 1 1 -1\nv -1 1 -1\n"
                         "vt 0 0\nvt 1 0\nvt 1 1\nvt 0 1\nvn 0 0 1\nusemtl leaf\nf 1/1/1 2/2/1 3/3/1 4/4/1\n"}
             + (withWall ? "usemtl wall\nf 5/1/1 6/2/1 7/3/1 8/4/1\n" : "");
    }

    // Two texels side by side: the left half (u below 0.5) cut out
    static std::shared_ptr<const CutoutMask> leftHalfCutOut() {
      return std::make_shared<const CutoutMask>(2, 1, std::vector<UInt_8>{UInt_8{0}, UInt_8{255}});
    }

    // Points of the square's left and right halves, on both of its facets each
    static constexpr std::array<std::array<double, 2>, 2> LeftPoints{{{-0.25, -0.4}, {-0.25, 0.2}}};
    static constexpr std::array<std::array<double, 2>, 2> RightPoints{{{0.25, -0.2}, {0.25, 0.4}}};

    TEST_METHOD(cutoutsLetRaysThroughWhereTheMaskDoesntCover) {
      for (const auto withTree : {false, true}) {
        const auto mesh = meshOfObj(leafSquare(false), withTree);
        Assert::AreEqual(ASizeT{2}, mesh->getFaceCount(), L"the square's two facets", LINE_INFO());
        Assert::AreEqual(withTree, mesh->getGraph() != nullptr, L"with or without a KD-tree", LINE_INFO());
        Assert::IsNull(mesh->getCutout(1), L"no cutouts at first", LINE_INFO());
        const auto hits = [&](const std::array<double, 2> &point, const bool any) {
          FacetIntersection hit{};
          const auto rayCast = downAt(point[0], point[1]);
          const auto distance = any ? mesh->findAnyIntersection(rayCast, nullptr, hit)
                                    : mesh->findNearestIntersection(rayCast, nullptr, hit);
          if (distance < static_cast<Float>(100)) {
            Assert::AreEqual(One<UInt_32>(), hit.material, L"a hit names the leaf's material", LINE_INFO());
            assertNear(point[0] + 0.5, x(hit.texCoords), L"u at the hit");
            assertNear(point[1] + 0.5, y(hit.texCoords), L"v at the hit");
            return true;
          }
          assertNear(100, distance, L"a miss is the ray's reach");
          return false;
        };
        for (const auto any : {false, true}) {
          for (const auto &point : LeftPoints) {
            Assert::IsTrue(hits(point, any), L"without a mask the left half is there", LINE_INFO());
          }
        }

        const auto mask = leftHalfCutOut();
        mesh->setCutout(1, mask);
        Assert::IsTrue(mesh->getCutout(1) == mask.get(), L"the material's mask", LINE_INFO());
        Assert::IsNull(mesh->getCutout(0), L"none of no material", LINE_INFO());
        Assert::IsNull(mesh->getCutout(2), L"none of a material it doesn't have", LINE_INFO());
        for (const auto any : {false, true}) {
          for (const auto &point : LeftPoints) {
            Assert::IsFalse(hits(point, any), L"through the left half", LINE_INFO());
          }
          for (const auto &point : RightPoints) {
            Assert::IsTrue(hits(point, any), L"the right half is there", LINE_INFO());
          }
        }

        mesh->setCutout(1, nullptr);
        Assert::IsNull(mesh->getCutout(1), L"taken away", LINE_INFO());
        for (const auto any : {false, true}) {
          for (const auto &point : LeftPoints) {
            Assert::IsTrue(hits(point, any), L"the left half is back", LINE_INFO());
          }
        }
      }
    }

    TEST_METHOD(cutoutsShowWhatLiesBehindThem) {
      for (const auto withTree : {false, true}) {
        const auto mesh = meshOfObj(leafSquare(true), withTree);
        Assert::AreEqual(ASizeT{4}, mesh->getFaceCount(), L"two squares", LINE_INFO());
        Assert::AreEqual(ASizeT{2}, mesh->getMaterials().size(), L"of a material each", LINE_INFO());
        // the material and the distance of the hit
        const auto hitAt = [&](const std::array<double, 2> &point, const bool any) {
          FacetIntersection hit{};
          const auto rayCast = downAt(point[0], point[1]);
          const auto distance = any ? mesh->findAnyIntersection(rayCast, nullptr, hit)
                                    : mesh->findNearestIntersection(rayCast, nullptr, hit);
          return std::pair{hit.material, distance};
        };
        const auto assertHit = [&](const std::array<double, 2> &point, const bool any, const UInt_32 material,
                                   const double distance, const wchar_t *const what) {
          const auto [hitMaterial, hitDistance] = hitAt(point, any);
          Assert::AreEqual(material, hitMaterial, what, LINE_INFO());
          assertNear(distance, hitDistance, what);
        };
        // the rays start at z = 5: the leaf at 4.5, the wall at 5.5
        for (const auto &point : LeftPoints) {
          assertHit(point, false, One<UInt_32>(), 4.5, L"the leaf in front");
        }

        mesh->setCutout(1, leftHalfCutOut());
        Assert::IsNull(mesh->getCutout(2), L"the wall has none", LINE_INFO());
        for (const auto &point : LeftPoints) {
          assertHit(point, false, Two<UInt_32>(), 5.5, L"the wall through the leaf's left half");
          assertHit(point, true, Two<UInt_32>(), 5.5, L"any hit: the wall too, not the leaf that isn't there");
        }
        for (const auto &point : RightPoints) {
          assertHit(point, false, One<UInt_32>(), 4.5, L"the leaf's right half");
          Assert::IsTrue(hitAt(point, true).second < static_cast<Float>(100), L"any hit", LINE_INFO());
        }

        // the wall's mask instead: the leaf whole, the wall's left half open
        mesh->setCutout(1, nullptr);
        mesh->setCutout(2, leftHalfCutOut());
        Assert::IsNull(mesh->getCutout(1), L"the leaf has none now", LINE_INFO());
        Assert::IsNotNull(mesh->getCutout(2), L"the wall has", LINE_INFO());
        for (const auto &point : LeftPoints) {
          assertHit(point, false, One<UInt_32>(), 4.5, L"the leaf whole again");
        }
        // from behind: the wall first
        for (const auto &[points, material, distance] :
             {std::tuple{LeftPoints, One<UInt_32>(), 5.5}, std::tuple{RightPoints, Two<UInt_32>(), 4.5}}) {
          for (const auto &point : points) {
            FacetIntersection hit{};
            const RayCast up{
                Ray{Float4{static_cast<Float>(point[0]), static_cast<Float>(point[1]), static_cast<Float>(-5),
                           One<Float>()},
                    OneZ<Float4>()},
                Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(100)
            };
            assertNear(distance, mesh->findNearestIntersection(up, nullptr, hit), L"from behind");
            Assert::AreEqual(material, hit.material, L"the wall where it is there, else the leaf", LINE_INFO());
          }
        }
      }
    }

    TEST_METHOD(cutoutsOfManyFacetsMatchTheirMaskThroughTheTree) {
      // a strip of 64 squares along x (two facets each), each with the whole image on it
      std::string text = "vt 0 0\nvt 1 0\nvt 1 1\nvt 0 1\n";
      for (auto square = 0; square <= 64; ++square) {
        text += "v " + std::to_string(square) + " 0 0\nv " + std::to_string(square) + " 1 0\n";
      }
      text += "usemtl cards\n";
      for (auto square = 0; square < 64; ++square) {
        const auto v = 2 * square + 1;
        text += "f " + std::to_string(v) + "/1 " + std::to_string(v + 2) + "/2 " + std::to_string(v + 3) + "/3 "
            + std::to_string(v + 1) + "/4\n";
      }
      const auto bruteForce = meshOfObj(text, false);
      const auto balanced = meshOfObj(text, true);
      Assert::AreEqual(ASizeT{128}, balanced->getFaceCount(), L"two facets per square", LINE_INFO());
      Assert::IsNotNull(balanced->getGraph(), L"KD-tree built", LINE_INFO());
      // a checker of 2 x 2 texels: the lower left and the upper right there
      const auto mask = std::make_shared<const CutoutMask>(
          2, 2, std::vector<UInt_8>{UInt_8{255}, UInt_8{0}, UInt_8{0}, UInt_8{255}}
      );
      bruteForce->setCutout(1, mask);
      balanced->setCutout(1, mask);
      // points of the four texels, on both facets of a square
      constexpr std::array<std::array<double, 2>, 6> points{
          {{0.2, 0.3}, {0.7, 0.2}, {0.3, 0.8}, {0.8, 0.7}, {0.6, 0.9}, {0.9, 0.3}}
      };
      auto there = 0;
      auto open = 0;
      // the strip is 64 by 1, loaded with its width as 1: from -32 to 32 along x
      for (auto square = 0; square < 64; ++square) {
        for (const auto &point : points) {
          const auto rayCast = downAt(square - 32 + point[0], point[1] - 0.5);
          const auto covered = mask->covers(
              Float4(static_cast<Float>(point[0]), static_cast<Float>(point[1]), Zero<Float>(), Zero<Float>())
          );
          ++(covered ? there : open);
          const auto expected = covered ? 5.0 : 100.0;
          FacetIntersection hit{};
          assertNear(expected, bruteForce->findNearestIntersection(rayCast, nullptr, hit), L"facet by facet");
          assertNear(expected, bruteForce->findAnyIntersection(rayCast, nullptr, hit), L"facet by facet, any hit");
          assertNear(expected, balanced->findNearestIntersection(rayCast, nullptr, hit), L"through the tree");
          if (covered) {
            assertNear(point[0], x(hit.texCoords), L"u at the hit");
            assertNear(point[1], y(hit.texCoords), L"v at the hit");
          }
          assertNear(expected, balanced->findAnyIntersection(rayCast, nullptr, hit), L"through the tree, any hit");
        }
      }
      Assert::AreEqual(64 * 3, there, L"half of the points are there", LINE_INFO());
      Assert::AreEqual(64 * 3, open, L"half are cut out", LINE_INFO());
    }

    // A ray with a width hits a cutout where it covers a part of the ray, and tells how much; one without a width hits
    // it or not, at its point
    TEST_METHOD(raysWithAWidthTellHowMuchACutoutCovers) {
      // 256 x 256 texels, a quarter of them there
      std::vector<UInt_8> opacities(256 * 256, UInt_8{0});
      for (auto row = 0; row < 256; row += 2) {
        for (auto column = 0; column < 256; column += 2) {
          opacities[static_cast<size_t>(256 * row + column)] = UInt_8{255};
        }
      }
      for (const auto withTree : {false, true}) {
        const auto mesh = meshOfObj(leafSquare(true), withTree);
        Assert::IsFalse(mesh->hasImageMaps(), L"no maps at first", LINE_INFO());
        mesh->setCutout(1, std::make_shared<const CutoutMask>(256, 256, opacities));
        Assert::IsTrue(mesh->hasImageMaps(), L"a cutout", LINE_INFO());
        const auto assertHit = [&](const RayCast &rayCast, const double distance, const double coverage,
                                   const wchar_t *const what) {
          for (const auto any : {false, true}) {
            FacetIntersection hit{};
            assertNear(
                distance,
                any ? mesh->findAnyIntersection(rayCast, nullptr, hit)
                    : mesh->findNearestIntersection(rayCast, nullptr, hit),
                what
            );
            Assert::AreEqual(static_cast<Float>(coverage), hit.coverage, static_cast<Float>(0.005), what, LINE_INFO());
          }
        };
        // the middle of a texel that is there and of one that is cut out, on both facets
        for (const auto &corner : {std::array{100, 30}, std::array{30, 100}}) {
          const auto there = downAt((corner[0] + 0.5) / 256 - 0.5, (corner[1] + 0.5) / 256 - 0.5);
          const auto open = downAt((corner[0] + 1.5) / 256 - 0.5, (corner[1] + 0.5) / 256 - 0.5);
          assertHit(there, 4.5, 1, L"without a width: the leaf");
          assertHit(open, 5.5, 1, L"without a width: the wall behind it");
          for (const auto &ray : {there, open}) {
            auto wide = ray;
            wide.width = static_cast<Float>(16.0 / 256);
            assertHit(wide, 4.5, 0.25, L"many texels: a quarter of the ray");
            // the same width at the leaf by a ray that starts as a point
            wide.width = Zero<Float>();
            wide.spread = static_cast<Float>(16.0 / 256 / 4.5);
            assertHit(wide, 4.5, 0.25, L"as wide at the leaf");
          }
          auto narrow = there;
          narrow.width = static_cast<Float>(0.25 / 256);
          assertHit(narrow, 4.5, 1, L"within the texel that is there");
          narrow = open;
          narrow.width = static_cast<Float>(0.25 / 256);
          assertHit(narrow, 5.5, 1, L"within the one that is cut out");
        }

        // what it covers less of than MinCoverage isn't hit
        mesh->setCutout(1, std::make_shared<const CutoutMask>(1, 1, std::vector<UInt_8>{UInt_8{0}}));
        auto wide = downAt(0.1, 0.2);
        wide.width = Half<Float>();
        assertHit(wide, 5.5, 1, L"cut out everywhere");
      }
    }

    // A square of two facets in the material "paint" with the texture coordinates of its corners (from the lower
    // left one counter-clockwise)
    static std::string paintedSquare(const std::string &textureCoordinates) {
      return "v -1 -1 0\nv 1 -1 0\nv 1 1 0\nv -1 1 0\n" + textureCoordinates
             + "vn 0 0 1\nusemtl paint\nf 1/1/1 2/2/1 3/3/1 4/4/1\n";
    }

    // Two texels side by side: the left one tilted along u, the right one along v (blue, green, red, alpha each)
    static std::shared_ptr<const NormalMap> tiltedAlongUThenV() {
      return std::make_shared<const NormalMap>(
          2, 1, std::vector<unsigned char>{255, 128, 255, 255, 255, 255, 128, 255}, One<Float>()
      );
    }

    static void assertNormal(
        const Float4 &actual, const double ex, const double ey, const double ez, const wchar_t *const what,
        const double tolerance = 1e-4
    ) {
      Assert::AreEqual(static_cast<Float>(ex), x(actual), static_cast<Float>(tolerance), what, LINE_INFO());
      Assert::AreEqual(static_cast<Float>(ey), y(actual), static_cast<Float>(tolerance), what, LINE_INFO());
      Assert::AreEqual(static_cast<Float>(ez), z(actual), static_cast<Float>(tolerance), what, LINE_INFO());
    }

    TEST_METHOD(normalMapsBendTheSmoothNormalAsTheMapTells) {
      const auto diagonal = std::sqrt(0.5);
      for (const auto withTree : {false, true}) {
        const auto mesh = meshOfObj(paintedSquare("vt 0 0\nvt 1 0\nvt 1 1\nvt 0 1\n"), withTree);
        Assert::IsNull(mesh->getNormalMap(1), L"no normal map at first", LINE_INFO());
        FacetIntersection plain{};
        assertNear(5, mesh->findNearestIntersection(downAt(-0.25, -0.4), nullptr, plain), L"hits the square");
        assertNormal(plain.smoothedNormal, 0, 0, 1, L"the file's normal");

        const auto map = tiltedAlongUThenV();
        mesh->setNormalMap(1, map);
        Assert::IsTrue(mesh->getNormalMap(1) == map.get(), L"the material's map", LINE_INFO());
        Assert::IsNull(mesh->getNormalMap(0), L"none of no material", LINE_INFO());
        Assert::IsNull(mesh->getNormalMap(2), L"none of a material it doesn't have", LINE_INFO());
        // on both facets of the square, in both texels
        for (const auto &points : {LeftPoints, RightPoints}) {
          for (const auto &point : points) {
            for (const auto any : {false, true}) {
              FacetIntersection hit{};
              const auto rayCast = downAt(point[0], point[1]);
              assertNear(
                  5,
                  any ? mesh->findAnyIntersection(rayCast, nullptr, hit)
                      : mesh->findNearestIntersection(rayCast, nullptr, hit),
                  L"hits the square"
              );
              if (any) {
                // a shadow ray's occluder: no bend
                assertNormal(hit.smoothedNormal, 0, 0, 1, L"an any hit keeps the facet's smooth normal");
                continue;
              }
              const auto expected = NormalMap::bend(
                  map->sample(hit.texCoords), OneZ<Float4>(), OneZ<Float4>(), OneX<Float4>() + OneW<Float4>()
              );
              assertNormal(hit.smoothedNormal, x(expected), y(expected), z(expected), L"as NormalMap::bend tells");
              if (point[0] < 0) {
                assertNormal(hit.smoothedNormal, diagonal, 0, diagonal, L"the left texel: towards u, +x", 0.005);
              } else {
                assertNormal(hit.smoothedNormal, 0, diagonal, diagonal, L"the right texel: towards v, +y", 0.005);
              }
              Assert::AreEqual(w(plain.smoothedNormal), w(hit.smoothedNormal), L"its w as it was", LINE_INFO());
              assertNormal(hit.surfaceNormal, 0, 0, 1, L"the facet's own normal stays");
              Assert::IsTrue(
                  allTrue(hit.surfaceNormal == plain.surfaceNormal), L"the facet's own normal stays", LINE_INFO()
              );
            }
          }
        }

        mesh->setNormalMap(1, nullptr);
        Assert::IsNull(mesh->getNormalMap(1), L"taken away", LINE_INFO());
        FacetIntersection again{};
        assertNear(5, mesh->findNearestIntersection(downAt(-0.25, -0.4), nullptr, again), L"hits the square");
        assertNormal(again.smoothedNormal, 0, 0, 1, L"the file's normal again");
      }
    }

    TEST_METHOD(normalMapsBendAlikeOnBothSidesOfASmoothEdge)
    {
        // a roof, smooth across its ridge x = 0, whose facets' texture coordinates run another way each: seen from
        // above u grows 39 degrees to the right of +x on the left facet and 22 to the left of it on the right one, so
        // by the facets' own tangents the bend would jump there
        const std::string roof =
            "v 0 -1 0\nv 0 1 0\nv -1 0 -1\nv 1 0 -1\nvt 0.5 0\nvt 0.5 1\nvt 0.2 0.1\nvt 0.9 0.3\n"
            "vn 0 0 1\nvn -1 0 1\nvn 1 0 1\nusemtl paint\nf 1/1/1 2/2/1 3/3/2\nf 2/2/1 1/1/1 4/4/3\n";
        for (const auto withTree : {false, true})
        {
            const auto mesh = meshOfObj(roof, withTree);
            const auto before = mesh->getMemory().hits;
            // the same tilt along u everywhere
            mesh->setNormalMap(
                1, std::make_shared<const NormalMap>(1, 1, std::vector<unsigned char>{255, 128, 255, 255}, One<Float>())
            );
            Assert::AreEqual(before + 2 * sizeof(FacetTangents), mesh->getMemory().hits, L"tangents", LINE_INFO());
            const auto bentAt = [&mesh](const double px, const double py)
            {
                FacetIntersection hit{};
                Assert::IsTrue(
                    mesh->findNearestIntersection(downAt(px, py), nullptr, hit) < static_cast<Float>(100),
                    L"hits the roof", LINE_INFO()
                );
                return hit.smoothedNormal;
            };
            for (const auto along : {-0.4, 0.0, 0.3})
            {
                const auto left = bentAt(-1e-4, along);
                Assert::IsTrue(std::abs(z(left)) < static_cast<Float>(0.8), L"bent by about 45 degrees", LINE_INFO());
                assertNormal(bentAt(1e-4, along), x(left), y(left), z(left), L"the same on the other side", 2e-3);
            }
        }
    }

    TEST_METHOD(filteredNormalIsBentByTheMapsMean) {
      for (const auto withTree : {false, true}) {
        // u runs against x: the tangents turn along
        const auto mesh = meshOfObj(paintedSquare("vt 1 0\nvt 0 0\nvt 0 1\nvt 1 1\n"), withTree);
        const auto hitAt = [&](const double px, const double py) {
          FacetIntersection hit{};
          assertNear(5, mesh->findNearestIntersection(downAt(px, py), nullptr, hit), L"hits the square");
          return hit;
        };
        const auto wide = Float4(static_cast<Float>(8), Zero<Float>(), Zero<Float>(), static_cast<Float>(8));
        Assert::IsTrue(
            allTrue(mesh->filteredNormal(hitAt(0.2, 0.3), wide) == Zero<Float4>()), L"no map", LINE_INFO()
        );
        Assert::IsFalse(mesh->hasImageMaps(), L"no maps", LINE_INFO());

        const auto map = tiltedAlongUThenV();
        mesh->setNormalMap(1, map);
        Assert::IsTrue(mesh->hasImageMaps(), L"a normal map", LINE_INFO());
        for (const auto &points : {LeftPoints, RightPoints}) {
          for (const auto &point : points) {
            const auto hit = hitAt(point[0], point[1]);
            Assert::IsTrue(
                allTrue(mesh->filteredNormal(hit, Zero<Float4>()) == Zero<Float4>()), L"the hit's is as good",
                LINE_INFO()
            );
            // the mean of (1, 0, 1) and (0, 1, 1), u against x
            const auto mean = mesh->filteredNormal(hit, wide);
            const auto third = std::sqrt(1.0 / 6);
            assertNormal(mean, -third, third, 2 * third, L"the mean's, whatever the point", 0.005);
            Assert::AreEqual(One<Float>(), w(mean), L"w 1", LINE_INFO());

            // a footprint along v alone, at the texels' centers: the texel's own normal as sample gives it, for which
            // the coordinates must be found again from the point
            const auto alongV = mesh->filteredNormal(
                hit, Float4(Zero<Float>(), Zero<Float>(), Zero<Float>(), static_cast<Float>(8))
            );
            assertNormal(
                alongV, x(hit.smoothedNormal), y(hit.smoothedNormal), z(hit.smoothedNormal), L"the point's texel", 0.005
            );
          }
        }
      }
    }

    TEST_METHOD(normalMapsFollowMirroredAndTurnedTextureCoordinates) {
      const auto diagonal = std::sqrt(0.5);
      const auto bentAt = [](const Mesh &mesh, const double px, const double py) {
        FacetIntersection hit{};
        assertNear(5, mesh.findNearestIntersection(downAt(px, py), nullptr, hit), L"hits the square");
        return hit.smoothedNormal;
      };
      for (const auto withTree : {false, true}) {
        // u from right to left: the left texel lies on the right
        const auto mirroredU = meshOfObj(paintedSquare("vt 1 0\nvt 0 0\nvt 0 1\nvt 1 1\n"), withTree);
        mirroredU->setNormalMap(1, tiltedAlongUThenV());
        for (const auto &point : RightPoints) {
          assertNormal(bentAt(*mirroredU, point[0], point[1]), -diagonal, 0, diagonal, L"towards u, -x", 0.005);
        }
        for (const auto &point : LeftPoints) {
          assertNormal(bentAt(*mirroredU, point[0], point[1]), 0, diagonal, diagonal, L"towards v, still +y", 0.005);
        }

        // v from top to bottom
        const auto mirroredV = meshOfObj(paintedSquare("vt 0 1\nvt 1 1\nvt 1 0\nvt 0 0\n"), withTree);
        mirroredV->setNormalMap(1, tiltedAlongUThenV());
        for (const auto &point : LeftPoints) {
          assertNormal(bentAt(*mirroredV, point[0], point[1]), diagonal, 0, diagonal, L"towards u, still +x", 0.005);
        }
        for (const auto &point : RightPoints) {
          assertNormal(bentAt(*mirroredV, point[0], point[1]), 0, -diagonal, diagonal, L"towards v, -y", 0.005);
        }

        // turned by a quarter: u up along y, v along -x; the left texel (u below 0.5) is the lower half
        const auto turned = meshOfObj(paintedSquare("vt 0 1\nvt 0 0\nvt 1 0\nvt 1 1\n"), withTree);
        turned->setNormalMap(1, tiltedAlongUThenV());
        assertNormal(bentAt(*turned, 0.2, -0.25), 0, diagonal, diagonal, L"towards u, +y", 0.005);
        assertNormal(bentAt(*turned, -0.4, -0.25), 0, diagonal, diagonal, L"on the other facet too", 0.005);
        assertNormal(bentAt(*turned, 0.4, 0.25), -diagonal, 0, diagonal, L"towards v, -x", 0.005);
        assertNormal(bentAt(*turned, -0.2, 0.25), -diagonal, 0, diagonal, L"on the other facet too", 0.005);
      }
    }

    TEST_METHOD(normalMapsAndCutoutsLeaveOtherMaterialsAlone) {
      // a square of two facets of a material each, the second one's normals tilted towards +x
      const std::string text = "v -1 -1 0\nv 1 -1 0\nv 1 1 0\nv -1 1 0\nvt 0 0\nvt 1 0\nvt 1 1\nvt 0 1\nvn 0 0 1\n"
                               "vn 2 0 2\nusemtl front\nf 1/1/1 2/2/1 3/3/1\nusemtl side\nf 1/1/2 3/3/2 4/4/2\n";
      const auto diagonal = std::sqrt(0.5);
      for (const auto withTree : {false, true}) {
        const auto mesh = meshOfObj(text, withTree);
        // tilted along v everywhere, and cut out everywhere
        mesh->setNormalMap(
            1, std::make_shared<const NormalMap>(1, 1, std::vector<unsigned char>{255, 255, 128, 255}, One<Float>())
        );
        Assert::IsNull(mesh->getNormalMap(2), L"the second has none", LINE_INFO());

        FacetIntersection first{};
        assertNear(5, mesh->findNearestIntersection(downAt(0.25, -0.25), nullptr, first), L"hits the first facet");
        assertNormal(first.smoothedNormal, 0, diagonal, diagonal, L"the first material's is bent", 0.005);
        FacetIntersection second{};
        assertNear(5, mesh->findNearestIntersection(downAt(-0.25, 0.25), nullptr, second), L"hits the second facet");
        Assert::AreEqual(Two<UInt_32>(), second.material, L"the second material", LINE_INFO());
        assertNormal(second.smoothedNormal, diagonal, 0, diagonal, L"the file's normal as it is");
        assertNormal(second.surfaceNormal, 0, 0, 1, L"the facet's own normal");

        mesh->setCutout(1, std::make_shared<const CutoutMask>(1, 1, std::vector<UInt_8>{UInt_8{0}}));
        FacetIntersection hit{};
        assertNear(100, mesh->findNearestIntersection(downAt(0.25, -0.25), nullptr, hit), L"the first is cut out");
        assertNear(100, mesh->findAnyIntersection(downAt(0.25, -0.25), nullptr, hit), L"for any hit too");
        assertNear(5, mesh->findNearestIntersection(downAt(-0.25, 0.25), nullptr, hit), L"the second is there");
        assertNear(5, mesh->findAnyIntersection(downAt(-0.25, 0.25), nullptr, hit), L"for any hit too");
        assertNormal(hit.smoothedNormal, diagonal, 0, diagonal, L"with the file's normal");
      }
    }

    TEST_METHOD(smoothPointsLieOnTheSphereItStandsFor) {
      TempFile file{".off"};
      writeSphere(file);
      const auto radius = Half<Float>();
      for (const auto hollow : {false, true}) {
        const auto mesh = Mesh::loadFromOffFile(
            file.str(), hollow, std::make_unique<WideKDTreeTraverser<FacetIntersection>>(),
            std::make_unique<ObjectSAHKDTreeBalancer>()
        );
        auto deepest = Zero<Float>();
        for (auto index = 0; index < 500; ++index) {
          // evenly over the sphere, from outside, for the hollow one from inside (not in a plane of its edges)
          const auto around = index * 2.4 + 0.1;
          const auto height = 1 - (2 * index + 1) / 500.0;
          const auto across = std::sqrt(1 - height * height);
          const auto direction = Float4(
              static_cast<Float>(across * std::cos(around)), static_cast<Float>(height),
              static_cast<Float>(across * std::sin(around)), Zero<Float>()
          );
          const auto start = hollow ? OneW<Float4>() : oneW(direction);
          FacetIntersection hit{};
          const auto distance = mesh->findNearestIntersection(
              RayCast{
                  Ray{start, hollow ? direction : -direction}, cullingOrientationToMask(-1), Size2(0, 0),
                  static_cast<Float>(10)
              },
              nullptr, hit
          );
          Assert::AreEqual(radius, distance, static_cast<Float>(0.01), hollow ? L"in" : L"out", LINE_INFO());
          SmoothPoint point;
          const auto smooth = mesh->smoothPointAt(hit, point);
          Assert::AreEqual(!hollow, smooth, L"where it bulges", LINE_INFO());
          if (smooth) {
            const auto depth = radius - length3(hit.msVertex);
            deepest = std::max(deepest, depth);
            // (within a twentieth of how deep its facets lie below it)
            Assert::AreEqual(radius, length3(point.msVertex), static_cast<Float>(1.2e-4), L"on it", LINE_INFO());
            Assert::AreEqual(
                One<Float>(), dot3(point.normal, normalize3(zeroW(point.msVertex))), static_cast<Float>(1e-4),
                L"its normal", LINE_INFO()
            );
            // the hit seen as the mesh's other side has none
            hit.msSurfaceNormal = -hit.msSurfaceNormal;
            Assert::IsFalse(mesh->smoothPointAt(hit, point), L"not from behind", LINE_INFO());
          }
        }
        Assert::IsTrue(hollow || deepest > static_cast<Float>(2e-3), L"facets below it", LINE_INFO());
      }

      // flat facets have none
      const auto plane = Mesh::buildPlaneMesh();
      FacetIntersection hit{};
      for (const auto side : {One<Float>(), NegativeOne<Float>()}) {
        const auto away = static_cast<Float>(3) * side;
        static_cast<void>(plane->findNearestIntersection(
            RayCast{
                Ray{Float4(static_cast<Float>(0.1), static_cast<Float>(0.2), away, One<Float>()),
                    OneZ<Float4>() * Float4(-side)},
                Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(10)
            },
            nullptr, hit
        ));
      }
      SmoothPoint point;
      Assert::IsNotNull(hit.node, L"hit", LINE_INFO());
      Assert::IsFalse(plane->smoothPointAt(hit, point), L"a plane is flat", LINE_INFO());
      Assert::IsFalse(plane->smoothPointAt(FacetIntersection{}, point), L"no facet", LINE_INFO());
    }

    TEST_METHOD(aMeshWithoutMaterialsHasNoMaps) {
      const auto mesh = Mesh::buildCubeMesh();
      Assert::IsNull(mesh->getCutout(0), L"no cutout", LINE_INFO());
      Assert::IsNull(mesh->getCutout(1), L"no cutout", LINE_INFO());
      Assert::IsNull(mesh->getNormalMap(0), L"no normal map", LINE_INFO());
      Assert::IsNull(mesh->getNormalMap(1), L"no normal map", LINE_INFO());
    }

    TEST_METHOD(objFileThatDoesntReadGivesAMeshWithoutFaces) {
      for (const auto *const text : {"v 0 0 0\nv 1 0 0\nv 0 1 0\n", "v 0 0 0\nv 1 0 0\nv 0 1 0\nf 1 2 4\n"}) {
        TempFile file{".obj"};
        writeText(file, text);
        const auto mesh = Mesh::loadFromObjFile(file.str(), nullptr, nullptr);
        Assert::AreEqual(ASizeT{0}, mesh->getFaceCount(), L"no faces", LINE_INFO());
        Assert::IsTrue(mesh->getVertices().empty(), L"no vertices", LINE_INFO());
      }
      const auto missing = Mesh::loadFromObjFile("there is no such file.obj", nullptr, nullptr);
      Assert::AreEqual(ASizeT{0}, missing->getFaceCount(), L"no file, no faces", LINE_INFO());
    }
  };
}
