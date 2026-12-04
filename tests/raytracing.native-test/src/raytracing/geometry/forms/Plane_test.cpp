#include "raytracing_tests.h"

namespace raytracer::test {
  TEST_CLASS(PlaneTest) {
  public:
    TEST_METHOD(constructsDefault) {
      const Plane plane{};
      Assert::IsTrue(plane.isInfinite(), L"plane should be infinite", LINE_INFO());
    }

    TEST_METHOD(constructsFromOriginAndNormal) {
      const Plane plane{Zero<Float4>(), OneY<Float4>()};
      Assert::IsTrue(plane.isInfinite(), L"should be infinite", LINE_INFO());
    }

    TEST_METHOD(findNearestIntersectionHitsDefaultPlane) {
      const Plane plane{};
      const Ray ray{Float4{Zero<Float>(), Zero<Float>(), static_cast<Float>(-5), Zero<Float>()}, OneZ<Float4>()};
      const RayCast rayCast{ray, Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(100)};
      FacetIntersection intersection{};

      const auto distance = plane.findNearestIntersection(rayCast, nullptr, intersection);

      Assert::AreEqual(static_cast<Float>(5), distance, L"should hit z=0 plane at distance 5", LINE_INFO());
    }

    TEST_METHOD(findNearestIntersectionHitsFromNegativeZ) {
      const Plane plane{};
      const Ray ray{
          Float4{static_cast<Float>(3), Two<Float>(), static_cast<Float>(-10), Zero<Float>()}, OneZ<Float4>()
      };
      const RayCast rayCast{ray, Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(100)};
      FacetIntersection intersection{};

      const auto distance = plane.findNearestIntersection(rayCast, nullptr, intersection);

      Assert::AreEqual(static_cast<Float>(10), distance, L"should hit z=0 at distance 10", LINE_INFO());
    }

    TEST_METHOD(findNearestIntersectionMissesParallelRay) {
      const Plane plane{};
      const Ray ray{Float4{Zero<Float>(), Zero<Float>(), static_cast<Float>(-5), Zero<Float>()}, OneX<Float4>()};
      const RayCast rayCast{ray, Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(100)};
      FacetIntersection intersection{};

      const auto distance = plane.findNearestIntersection(rayCast, nullptr, intersection);

      Assert::AreEqual(static_cast<Float>(100), distance, L"parallel ray should miss", LINE_INFO());
    }

    TEST_METHOD(findNearestIntersectionMissesRayAwayFromPlane) {
      const Plane plane{};
      const Ray ray{
          Float4{Zero<Float>(), Zero<Float>(), static_cast<Float>(-5), Zero<Float>()},
          Float4{Zero<Float>(), Zero<Float>(), NegativeOne<Float>(), Zero<Float>()}
      };
      const RayCast rayCast{ray, Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(100)};
      FacetIntersection intersection{};

      const auto distance = plane.findNearestIntersection(rayCast, nullptr, intersection);

      Assert::AreEqual(static_cast<Float>(100), distance, L"ray going away should miss", LINE_INFO());
    }

    TEST_METHOD(findNearestIntersectionBeyondMaxDistance) {
      const Plane plane{};
      const Ray ray{Float4{Zero<Float>(), Zero<Float>(), static_cast<Float>(-5), Zero<Float>()}, OneZ<Float4>()};
      const RayCast rayCast{ray, Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(3)};
      FacetIntersection intersection{};

      const auto distance = plane.findNearestIntersection(rayCast, nullptr, intersection);

      Assert::AreEqual(
          static_cast<Float>(3), distance, L"hit beyond maxDistance should return maxDistance", LINE_INFO()
      );
    }

    TEST_METHOD(findNearestIntersectionSetsNormal) {
      const Plane plane{};
      const Ray ray{Float4{Zero<Float>(), Zero<Float>(), static_cast<Float>(-5), Zero<Float>()}, OneZ<Float4>()};
      const RayCast rayCast{ray, Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(100)};
      FacetIntersection intersection{};

      plane.findNearestIntersection(rayCast, nullptr, intersection);

      Assert::AreEqual(Zero<Float>(), x(intersection.surfaceNormal), L"normal x", LINE_INFO());
      Assert::AreEqual(Zero<Float>(), y(intersection.surfaceNormal), L"normal y", LINE_INFO());
      Assert::AreEqual(One<Float>(), z(intersection.surfaceNormal), L"normal z should be +z", LINE_INFO());
    }

    TEST_METHOD(findNearestIntersectionSetsVertex) {
      const Plane plane{};
      const Ray ray{Float4{Two<Float>(), static_cast<Float>(3), static_cast<Float>(-5), Zero<Float>()}, OneZ<Float4>()};
      const RayCast rayCast{ray, Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(100)};
      FacetIntersection intersection{};

      plane.findNearestIntersection(rayCast, nullptr, intersection);

      Assert::AreEqual(Two<Float>(), x(intersection.vertex), L"vertex x should match ray origin x", LINE_INFO());
      Assert::AreEqual(
          static_cast<Float>(3), y(intersection.vertex), L"vertex y should match ray origin y", LINE_INFO()
      );
      Assert::AreEqual(Zero<Float>(), z(intersection.vertex), L"vertex z should be on z=0 plane", LINE_INFO());
    }

    TEST_METHOD(findNearestIntersectionSetsNode) {
      const Plane plane{};
      const Ray ray{Float4{Zero<Float>(), Zero<Float>(), static_cast<Float>(-5), Zero<Float>()}, OneZ<Float4>()};
      const RayCast rayCast{ray, Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(100)};
      FacetIntersection intersection{};

      plane.findNearestIntersection(rayCast, nullptr, intersection);

      Assert::IsTrue(intersection.node == &plane, L"node should point to plane", LINE_INFO());
    }

    TEST_METHOD(findNearestIntersectionYPlane) {
      const Plane plane{Zero<Float4>(), OneY<Float4>()};
      const Ray ray{Float4{Zero<Float>(), static_cast<Float>(-5), Zero<Float>(), Zero<Float>()}, OneY<Float4>()};
      const RayCast rayCast{ray, Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(100)};
      FacetIntersection intersection{};

      const auto distance = plane.findNearestIntersection(rayCast, nullptr, intersection);

      Assert::AreEqual(static_cast<Float>(5), distance, L"should hit y=0 plane at distance 5", LINE_INFO());
      Assert::AreEqual(Zero<Float>(), x(intersection.surfaceNormal), L"normal x", LINE_INFO());
      Assert::AreEqual(One<Float>(), y(intersection.surfaceNormal), L"normal y should be +y", LINE_INFO());
    }

    TEST_METHOD(findNearestIntersectionXPlane) {
      const Plane plane{Zero<Float4>(), OneX<Float4>()};
      const Ray ray{Float4{static_cast<Float>(-8), Zero<Float>(), Zero<Float>(), Zero<Float>()}, OneX<Float4>()};
      const RayCast rayCast{ray, Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(100)};
      FacetIntersection intersection{};

      const auto distance = plane.findNearestIntersection(rayCast, nullptr, intersection);

      Assert::AreEqual(static_cast<Float>(8), distance, L"should hit x=0 plane at distance 8", LINE_INFO());
    }

    TEST_METHOD(findNearestIntersectionDiagonalRay) {
      const Plane plane{};
      const auto dir = normalize3(Float4{One<Float>(), Zero<Float>(), One<Float>(), Zero<Float>()});
      const Ray ray{Float4{Zero<Float>(), Zero<Float>(), static_cast<Float>(-5), Zero<Float>()}, dir};
      const RayCast rayCast{ray, Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(100)};
      FacetIntersection intersection{};

      const auto distance = plane.findNearestIntersection(rayCast, nullptr, intersection);
      const Float expected = static_cast<Float>(5) * std::sqrt(Two<Float>());

      Assert::AreEqual(expected, distance, static_cast<Float>(0.001), L"diagonal distance to z=0", LINE_INFO());
    }

    TEST_METHOD(findNearestIntersectionFromPositiveZ) {
      const Plane plane{};
      const Ray ray{
          Float4{Zero<Float>(), Zero<Float>(), static_cast<Float>(5), Zero<Float>()},
          Float4{Zero<Float>(), Zero<Float>(), NegativeOne<Float>(), Zero<Float>()}
      };
      const RayCast rayCast{ray, Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(100)};
      FacetIntersection intersection{};

      const auto distance = plane.findNearestIntersection(rayCast, nullptr, intersection);

      Assert::AreEqual(static_cast<Float>(5), distance, L"should hit from +z side at distance 5", LINE_INFO());
    }

    TEST_METHOD(findNearestIntersectionBackfaceCulled) {
      const Plane plane{};
      const Ray ray{Float4{Zero<Float>(), Zero<Float>(), static_cast<Float>(-5), Zero<Float>()}, OneZ<Float4>()};
      const auto culling = blend<false, true, false, false>(MaskAll<Float4::VectorBoolType>(), Zero<Float4::VectorBoolType>());
      const RayCast rayCast{ray, culling, Size2(0, 0), static_cast<Float>(100)};
      FacetIntersection intersection{};

      const auto distance = plane.findNearestIntersection(rayCast, nullptr, intersection);

      Assert::AreEqual(
          static_cast<Float>(100), distance, L"backface culled ray hitting back of plane should miss", LINE_INFO()
      );
    }

    TEST_METHOD(findNearestIntersectionFrontfaceCulled) {
      const Plane plane{};
      const Ray ray{
          Float4{Zero<Float>(), Zero<Float>(), static_cast<Float>(5), Zero<Float>()},
          Float4{Zero<Float>(), Zero<Float>(), NegativeOne<Float>(), Zero<Float>()}
      };
      const auto culling = blend<false, true, false, false>(Zero<Float4::VectorBoolType>(), MaskAll<Float4::VectorBoolType>());
      const RayCast rayCast{ray, culling, Size2(0, 0), static_cast<Float>(100)};
      FacetIntersection intersection{};

      const auto distance = plane.findNearestIntersection(rayCast, nullptr, intersection);

      Assert::AreEqual(
          static_cast<Float>(100), distance, L"frontface culled ray hitting front of plane should miss", LINE_INFO()
      );
    }

    TEST_METHOD(findAnyIntersectionHits) {
      const Plane plane{};
      const Ray ray{Float4{Zero<Float>(), Zero<Float>(), static_cast<Float>(-5), Zero<Float>()}, OneZ<Float4>()};
      const RayCast rayCast{ray, Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(100)};
      FacetIntersection intersection{};

      const auto distance = plane.findAnyIntersection(rayCast, nullptr, intersection);

      Assert::AreEqual(static_cast<Float>(5), distance, L"findAny should match findNearest", LINE_INFO());
    }

    TEST_METHOD(findNearestIntersectionAtExactMaxDistance) {
      const Plane plane{};
      const Ray ray{Float4{Zero<Float>(), Zero<Float>(), static_cast<Float>(-5), Zero<Float>()}, OneZ<Float4>()};
      const RayCast rayCast{ray, Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(5)};
      FacetIntersection intersection{};

      const auto distance = plane.findNearestIntersection(rayCast, nullptr, intersection);

      Assert::AreEqual(static_cast<Float>(5), distance, L"t == maxDistance is out of reach", LINE_INFO());
    }

    TEST_METHOD(findNearestIntersectionJustWithinMaxDistance) {
      const Plane plane{};
      const Ray ray{Float4{Zero<Float>(), Zero<Float>(), static_cast<Float>(-5), Zero<Float>()}, OneZ<Float4>()};
      const RayCast rayCast{ray, Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(5.001)};
      FacetIntersection intersection{};

      const auto distance = plane.findNearestIntersection(rayCast, nullptr, intersection);

      Assert::AreEqual(static_cast<Float>(5), distance, L"t < maxDistance should hit", LINE_INFO());
    }

    TEST_METHOD(findNearestIntersectionRayOriginOnPlane) {
      const Plane plane{};
      const Ray ray{Zero<Float4>(), OneZ<Float4>()};
      const RayCast rayCast{ray, Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(100)};
      FacetIntersection intersection{};

      const auto distance = plane.findNearestIntersection(rayCast, nullptr, intersection);

      Assert::IsTrue(distance <= Zero<Float>(), L"ray on plane produces t=-0 (IEEE negative zero)", LINE_INFO());
    }

    TEST_METHOD(findNearestIntersectionRayOriginOnPlaneWithSelfOcclusion) {
      const Plane plane{};
      const Ray ray{Zero<Float4>(), OneZ<Float4>()};
      const auto originId = reinterpret_cast<ASizeT>(&plane);
      const RayCast rayCast{ray, Zero<Float4::VectorBoolType>(), Size2(0, originId), static_cast<Float>(100)};
      FacetIntersection intersection{};

      const auto distance = plane.findNearestIntersection(rayCast, nullptr, intersection);

      Assert::AreEqual(
          static_cast<Float>(100), distance, L"self-occlusion should filter t=0 hit on originating plane", LINE_INFO()
      );
    }

    TEST_METHOD(findNearestIntersectionSelfOcclusionNearSurface) {
      const Plane plane{};
      const Ray ray{Float4{Zero<Float>(), Zero<Float>(), static_cast<Float>(-1e-8), Zero<Float>()}, OneZ<Float4>()};
      const auto originId = reinterpret_cast<ASizeT>(&plane);
      const RayCast rayCast{ray, Zero<Float4::VectorBoolType>(), Size2(0, originId), static_cast<Float>(100)};
      FacetIntersection intersection{};

      const auto distance = plane.findNearestIntersection(rayCast, nullptr, intersection);

      Assert::AreEqual(
          static_cast<Float>(100), distance, L"self-occlusion should filter sub-epsilon intersection", LINE_INFO()
      );
    }

    TEST_METHOD(findNearestIntersectionSmoothedNormalMatchesSurfaceNormal) {
      const Plane plane{};
      const Ray ray{Float4{Zero<Float>(), Zero<Float>(), static_cast<Float>(-5), Zero<Float>()}, OneZ<Float4>()};
      const RayCast rayCast{ray, Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(100)};
      FacetIntersection intersection{};

      plane.findNearestIntersection(rayCast, nullptr, intersection);

      Assert::AreEqual(z(intersection.surfaceNormal), z(intersection.smoothedNormal), L"smoothed should match surface on plane", LINE_INFO());
    }

    TEST_METHOD(findNearestIntersectionModelSpaceMatchesWorldSpace) {
      const Plane plane{};
      const Ray ray{Float4{Two<Float>(), static_cast<Float>(3), static_cast<Float>(-5), Zero<Float>()}, OneZ<Float4>()};
      const RayCast rayCast{ray, Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(100)};
      FacetIntersection intersection{};

      plane.findNearestIntersection(rayCast, nullptr, intersection);

      Assert::AreEqual(x(intersection.vertex), x(intersection.msVertex), L"msVertex x should match vertex x", LINE_INFO());
      Assert::AreEqual(z(intersection.vertex), z(intersection.msVertex), L"msVertex z should match vertex z", LINE_INFO());
      Assert::AreEqual(z(intersection.surfaceNormal), z(intersection.msSurfaceNormal), L"msSurfaceNormal should match surfaceNormal", LINE_INFO());
    }

    TEST_METHOD(findNearestIntersectionOnPlaneParallelProducesNaNMiss) {
      const Plane plane{};
      const Ray ray{Zero<Float4>(), OneX<Float4>()};
      const RayCast rayCast{ray, Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(100)};
      FacetIntersection intersection{};

      const auto distance = plane.findNearestIntersection(rayCast, nullptr, intersection);

      Assert::AreEqual(
          static_cast<Float>(100), distance, L"on-plane parallel ray (0/0=NaN) should miss via outOfReach", LINE_INFO()
      );
    }
  };
}
