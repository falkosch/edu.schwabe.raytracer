#include "raytracing_tests.h"

namespace raytracer::test {
  TEST_CLASS(SphereTest) {
  public:
    TEST_METHOD(constructsDefault) {
      const Sphere sphere{};
      const auto box = sphere.getBounding();
      Assert::AreEqual(NegativeOne<Float>(), x(box.minimum), L"default min x", LINE_INFO());
      Assert::AreEqual(One<Float>(), x(box.maximum), L"default max x", LINE_INFO());
    }

    TEST_METHOD(constructsFromCenterAndRadius) {
      const Sphere sphere{
          Float4{One<Float>(), Two<Float>(), static_cast<Float>(3), Zero<Float>()}, static_cast<Float>(5)
      };
      const auto box = sphere.getBounding();
      Assert::AreEqual(static_cast<Float>(-4), x(box.minimum), L"min x", LINE_INFO());
      Assert::AreEqual(static_cast<Float>(6), x(box.maximum), L"max x", LINE_INFO());
    }

    TEST_METHOD(findNearestIntersectionHitsFromFront) {
      const Sphere sphere{Zero<Float4>(), One<Float>()};
      const Ray ray{Float4{Zero<Float>(), Zero<Float>(), static_cast<Float>(-5), Zero<Float>()}, OneZ<Float4>()};
      const RayCast rayCast{ray, Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(100)};
      FacetIntersection intersection{};

      const auto distance = sphere.findNearestIntersection(rayCast, nullptr, intersection);

      Assert::AreEqual(static_cast<Float>(4), distance, L"should hit front at z=-1", LINE_INFO());
      Assert::IsTrue(intersection.node == &sphere, L"node should point to sphere", LINE_INFO());
    }

    TEST_METHOD(findNearestIntersectionMisses) {
      const Sphere sphere{Zero<Float4>(), One<Float>()};
      const Ray ray{Float4{Zero<Float>(), Zero<Float>(), static_cast<Float>(-5), Zero<Float>()}, OneY<Float4>()};
      const RayCast rayCast{ray, Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(100)};
      FacetIntersection intersection{};

      const auto distance = sphere.findNearestIntersection(rayCast, nullptr, intersection);

      Assert::AreEqual(static_cast<Float>(100), distance, L"miss should return maxDistance", LINE_INFO());
    }

    TEST_METHOD(findNearestIntersectionTangent) {
      const Sphere sphere{Zero<Float4>(), One<Float>()};
      const Ray ray{Float4{Zero<Float>(), One<Float>(), static_cast<Float>(-5), Zero<Float>()}, OneZ<Float4>()};
      const RayCast rayCast{ray, Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(100)};
      FacetIntersection intersection{};

      const auto distance = sphere.findNearestIntersection(rayCast, nullptr, intersection);

      Assert::AreEqual(static_cast<Float>(5), distance, static_cast<Float>(0.001), L"tangent hit at z=0", LINE_INFO());
    }

    TEST_METHOD(findNearestIntersectionFromInsideNoCulling) {
      const Sphere sphere{Zero<Float4>(), One<Float>()};
      const Ray ray{Zero<Float4>(), OneZ<Float4>()};
      const RayCast rayCast{ray, Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(100)};
      FacetIntersection intersection{};

      const auto distance = sphere.findNearestIntersection(rayCast, nullptr, intersection);

      Assert::AreEqual(NegativeOne<Float>(), distance, L"no culling returns front-face hit behind ray", LINE_INFO());
    }

    TEST_METHOD(findNearestIntersectionFromInsideFrontfaceCulled) {
      const Sphere sphere{Zero<Float4>(), One<Float>()};
      const Ray ray{Zero<Float4>(), OneZ<Float4>()};
      const auto culling = blend<false, true, false, false>(Zero<Float4::VectorBoolType>(), MaskAll<Float4::VectorBoolType>());
      const RayCast rayCast{ray, culling, Size2(0, 0), static_cast<Float>(100)};
      FacetIntersection intersection{};

      const auto distance = sphere.findNearestIntersection(rayCast, nullptr, intersection);

      Assert::AreEqual(One<Float>(), distance, L"frontface culled should return backface exit at z=1", LINE_INFO());
    }

    TEST_METHOD(findNearestIntersectionBeyondMaxDistance) {
      const Sphere sphere{Zero<Float4>(), One<Float>()};
      const Ray ray{Float4{Zero<Float>(), Zero<Float>(), static_cast<Float>(-5), Zero<Float>()}, OneZ<Float4>()};
      const RayCast rayCast{ray, Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(3)};
      FacetIntersection intersection{};

      const auto distance = sphere.findNearestIntersection(rayCast, nullptr, intersection);

      Assert::AreEqual(
          static_cast<Float>(3), distance, L"hit beyond maxDistance should return maxDistance", LINE_INFO()
      );
    }

    TEST_METHOD(findNearestIntersectionSetsNormal) {
      const Sphere sphere{Zero<Float4>(), One<Float>()};
      const Ray ray{Float4{Zero<Float>(), Zero<Float>(), static_cast<Float>(-5), Zero<Float>()}, OneZ<Float4>()};
      const RayCast rayCast{ray, Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(100)};
      FacetIntersection intersection{};

      sphere.findNearestIntersection(rayCast, nullptr, intersection);

      // tolerance: the normalized normal may be off in the last bit
      Assert::AreEqual(
          Zero<Float>(), x(intersection.surfaceNormal), static_cast<Float>(1e-6), L"normal x", LINE_INFO()
      );
      Assert::AreEqual(
          Zero<Float>(), y(intersection.surfaceNormal), static_cast<Float>(1e-6), L"normal y", LINE_INFO()
      );
      Assert::AreEqual(
          NegativeOne<Float>(), z(intersection.surfaceNormal), static_cast<Float>(1e-6),
          L"normal z should point toward ray", LINE_INFO()
      );
    }

    TEST_METHOD(findNearestIntersectionSetsVertex) {
      const Sphere sphere{Zero<Float4>(), One<Float>()};
      const Ray ray{Float4{Zero<Float>(), Zero<Float>(), static_cast<Float>(-5), Zero<Float>()}, OneZ<Float4>()};
      const RayCast rayCast{ray, Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(100)};
      FacetIntersection intersection{};

      sphere.findNearestIntersection(rayCast, nullptr, intersection);

      Assert::AreEqual(Zero<Float>(), x(intersection.vertex), L"vertex x", LINE_INFO());
      Assert::AreEqual(Zero<Float>(), y(intersection.vertex), L"vertex y", LINE_INFO());
      Assert::AreEqual(NegativeOne<Float>(), z(intersection.vertex), L"vertex z", LINE_INFO());
    }

    TEST_METHOD(findNearestIntersectionOffCenter) {
      const Sphere sphere{Float4{static_cast<Float>(3), Zero<Float>(), Zero<Float>(), Zero<Float>()}, One<Float>()};
      const Ray ray{
          Float4{static_cast<Float>(3), Zero<Float>(), static_cast<Float>(-5), Zero<Float>()}, OneZ<Float4>()
      };
      const RayCast rayCast{ray, Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(100)};
      FacetIntersection intersection{};

      const auto distance = sphere.findNearestIntersection(rayCast, nullptr, intersection);

      Assert::AreEqual(static_cast<Float>(4), distance, L"should hit at distance 4", LINE_INFO());
      Assert::AreEqual(static_cast<Float>(3), x(intersection.vertex), L"vertex x should be 3", LINE_INFO());
      Assert::AreEqual(NegativeOne<Float>(), z(intersection.vertex), L"vertex z should be -1", LINE_INFO());
    }

    TEST_METHOD(findAnyIntersectionHits) {
      const Sphere sphere{Zero<Float4>(), One<Float>()};
      const Ray ray{Float4{Zero<Float>(), Zero<Float>(), static_cast<Float>(-5), Zero<Float>()}, OneZ<Float4>()};
      const RayCast rayCast{ray, Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(100)};
      FacetIntersection intersection{};

      const auto distance = sphere.findAnyIntersection(rayCast, nullptr, intersection);

      Assert::AreEqual(
          static_cast<Float>(4), distance, L"findAny should return same distance as findNearest", LINE_INFO()
      );
    }

    TEST_METHOD(findNearestIntersectionRayBehindSphere) {
      const Sphere sphere{Zero<Float4>(), One<Float>()};
      const Ray ray{Float4{Zero<Float>(), Zero<Float>(), static_cast<Float>(5), Zero<Float>()}, OneZ<Float4>()};
      const RayCast rayCast{ray, Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(100)};
      FacetIntersection intersection{};

      const auto distance = sphere.findNearestIntersection(rayCast, nullptr, intersection);

      Assert::AreEqual(static_cast<Float>(100), distance, L"sphere behind ray should miss", LINE_INFO());
    }

    TEST_METHOD(findNearestIntersectionWithLargeRadius) {
      const Sphere sphere{Zero<Float4>(), static_cast<Float>(10)};
      const Ray ray{Float4{Zero<Float>(), Zero<Float>(), static_cast<Float>(-20), Zero<Float>()}, OneZ<Float4>()};
      const RayCast rayCast{ray, Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(100)};
      FacetIntersection intersection{};

      const auto distance = sphere.findNearestIntersection(rayCast, nullptr, intersection);

      Assert::AreEqual(static_cast<Float>(10), distance, L"should hit at distance 10", LINE_INFO());
    }

    TEST_METHOD(findNearestIntersectionDiagonal) {
      const Sphere sphere{Zero<Float4>(), One<Float>()};
      const auto dir = normalize3(zeroW(One<Float4>()));
      const Ray ray{zeroW(Float4(static_cast<Float>(-5))), dir};
      const RayCast rayCast{ray, Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(100)};
      FacetIntersection intersection{};

      const auto distance = sphere.findNearestIntersection(rayCast, nullptr, intersection);
      const Float expected = std::sqrt(static_cast<Float>(75)) - One<Float>();

      Assert::AreEqual(expected, distance, static_cast<Float>(0.001), L"diagonal distance", LINE_INFO());
    }

    TEST_METHOD(findNearestIntersectionBackfaceCulledFromInside) {
      const Sphere sphere{Zero<Float4>(), One<Float>()};
      const Ray ray{Zero<Float4>(), OneZ<Float4>()};
      const auto culling = blend<false, true, false, false>(MaskAll<Float4::VectorBoolType>(), Zero<Float4::VectorBoolType>());
      const RayCast rayCast{ray, culling, Size2(0, 0), static_cast<Float>(100)};
      FacetIntersection intersection{};

      const auto distance = sphere.findNearestIntersection(rayCast, nullptr, intersection);

      Assert::AreEqual(
          NegativeOne<Float>(), distance, L"backface culled blocks exit but frontface at t=-1 still returned",
          LINE_INFO()
      );
    }

    TEST_METHOD(findNearestIntersectionBackfaceCulledFromOutside) {
      const Sphere sphere{Zero<Float4>(), One<Float>()};
      const Ray ray{Float4{Zero<Float>(), Zero<Float>(), static_cast<Float>(-5), Zero<Float>()}, OneZ<Float4>()};
      const auto culling = blend<false, true, false, false>(MaskAll<Float4::VectorBoolType>(), Zero<Float4::VectorBoolType>());
      const RayCast rayCast{ray, culling, Size2(0, 0), static_cast<Float>(100)};
      FacetIntersection intersection{};

      const auto distance = sphere.findNearestIntersection(rayCast, nullptr, intersection);

      Assert::AreEqual(static_cast<Float>(4), distance, L"backface culled still returns frontface hit", LINE_INFO());
    }

    TEST_METHOD(findNearestIntersectionAtExactMaxDistance) {
      const Sphere sphere{Zero<Float4>(), One<Float>()};
      const Ray ray{Float4{Zero<Float>(), Zero<Float>(), static_cast<Float>(-5), Zero<Float>()}, OneZ<Float4>()};
      const RayCast rayCast{ray, Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(4)};
      FacetIntersection intersection{};

      const auto distance = sphere.findNearestIntersection(rayCast, nullptr, intersection);

      Assert::AreEqual(static_cast<Float>(4), distance, L"t == maxDistance is out of reach", LINE_INFO());
    }

    TEST_METHOD(findNearestIntersectionJustWithinMaxDistance) {
      const Sphere sphere{Zero<Float4>(), One<Float>()};
      const Ray ray{Float4{Zero<Float>(), Zero<Float>(), static_cast<Float>(-5), Zero<Float>()}, OneZ<Float4>()};
      const RayCast rayCast{ray, Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(4.001)};
      FacetIntersection intersection{};

      const auto distance = sphere.findNearestIntersection(rayCast, nullptr, intersection);

      Assert::AreEqual(static_cast<Float>(4), distance, L"t < maxDistance should hit", LINE_INFO());
    }

    TEST_METHOD(findNearestIntersectionSetsTexCoords) {
      const Sphere sphere{Zero<Float4>(), One<Float>()};
      const Ray ray{Float4{Zero<Float>(), Zero<Float>(), static_cast<Float>(-5), Zero<Float>()}, OneZ<Float4>()};
      const RayCast rayCast{ray, Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(100)};
      FacetIntersection intersection{};

      sphere.findNearestIntersection(rayCast, nullptr, intersection);

      // vectorization::atan2(z,x) wraps std::atan2(x,z): atan2(0,-1)=π → u = π*(1/2π)+0.5 = 1.0
      Assert::AreEqual(
          One<Float>(), x(intersection.texCoords), static_cast<Float>(0.001), L"texCoord u for -z hit", LINE_INFO()
      );
      Assert::AreEqual(
          Half<Float>(), y(intersection.texCoords), static_cast<Float>(0.001), L"texCoord v for equator hit",
          LINE_INFO()
      );
      Assert::AreEqual(One<Float>(), w(intersection.texCoords), L"texCoord w should be 1", LINE_INFO());
    }

    TEST_METHOD(findNearestIntersectionTexCoordsForXHit) {
      const Sphere sphere{Zero<Float4>(), One<Float>()};
      const Ray ray{Float4{static_cast<Float>(-5), Zero<Float>(), Zero<Float>(), Zero<Float>()}, OneX<Float4>()};
      const RayCast rayCast{ray, Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(100)};
      FacetIntersection intersection{};

      sphere.findNearestIntersection(rayCast, nullptr, intersection);

      // vectorization::atan2(0,-1) wraps std::atan2(-1,0)=-π/2 → u = -π/2*(1/2π)+0.5 = 0.25
      Assert::AreEqual(
          static_cast<Float>(0.25), x(intersection.texCoords), static_cast<Float>(0.001), L"texCoord u for -x hit",
          LINE_INFO()
      );
      Assert::AreEqual(
          Half<Float>(), y(intersection.texCoords), static_cast<Float>(0.001), L"texCoord v for equator hit",
          LINE_INFO()
      );
    }

    TEST_METHOD(findNearestIntersectionOnSurfaceNoSelfOcclusion) {
      const Sphere sphere{Zero<Float4>(), One<Float>()};
      const Ray ray{Float4{Zero<Float>(), Zero<Float>(), NegativeOne<Float>(), Zero<Float>()}, OneZ<Float4>()};
      const RayCast rayCast{ray, Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(100)};
      FacetIntersection intersection{};

      const auto distance = sphere.findNearestIntersection(rayCast, nullptr, intersection);

      Assert::AreEqual(Zero<Float>(), distance, L"ray starting on surface should hit at t=0", LINE_INFO());
    }

    TEST_METHOD(findNearestIntersectionOnSurfaceWithSelfOcclusion) {
      const Sphere sphere{Zero<Float4>(), One<Float>()};
      const Ray ray{Float4{Zero<Float>(), Zero<Float>(), NegativeOne<Float>(), Zero<Float>()}, OneZ<Float4>()};
      const auto originId = reinterpret_cast<ASizeT>(&sphere);
      const RayCast rayCast{ray, Zero<Float4::VectorBoolType>(), Size2(0, originId), static_cast<Float>(100)};
      FacetIntersection intersection{};

      const auto distance = sphere.findNearestIntersection(rayCast, nullptr, intersection);

      Assert::AreEqual(Two<Float>(), distance, L"self-occlusion should skip t=0 hit, return t=2", LINE_INFO());
    }

    TEST_METHOD(findNearestIntersectionSmoothedNormalMatchesSurfaceNormal) {
      const Sphere sphere{Zero<Float4>(), One<Float>()};
      const Ray ray{Float4{Zero<Float>(), Zero<Float>(), static_cast<Float>(-5), Zero<Float>()}, OneZ<Float4>()};
      const RayCast rayCast{ray, Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(100)};
      FacetIntersection intersection{};

      sphere.findNearestIntersection(rayCast, nullptr, intersection);

      Assert::AreEqual(z(intersection.surfaceNormal), z(intersection.smoothedNormal), L"smoothed should match surface on sphere", LINE_INFO());
      Assert::AreEqual(x(intersection.surfaceNormal), x(intersection.smoothedNormal), L"smoothed x should match surface", LINE_INFO());
    }

    TEST_METHOD(findNearestIntersectionModelSpaceMatchesWorldSpace) {
      const Sphere sphere{Zero<Float4>(), One<Float>()};
      const Ray ray{Float4{Zero<Float>(), Zero<Float>(), static_cast<Float>(-5), Zero<Float>()}, OneZ<Float4>()};
      const RayCast rayCast{ray, Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(100)};
      FacetIntersection intersection{};

      sphere.findNearestIntersection(rayCast, nullptr, intersection);

      Assert::AreEqual(z(intersection.vertex), z(intersection.msVertex), L"msVertex z should match vertex z", LINE_INFO());
      Assert::AreEqual(z(intersection.surfaceNormal), z(intersection.msSurfaceNormal), L"msSurfaceNormal should match surfaceNormal", LINE_INFO());
    }

    TEST_METHOD(findNearestIntersectionNaNDirectionMisses) {
      const Sphere sphere{Zero<Float4>(), One<Float>()};
      const auto nan = std::numeric_limits<Float>::quiet_NaN();
      const Ray ray{
          Float4{Zero<Float>(), Zero<Float>(), static_cast<Float>(-5), Zero<Float>()},
          Float4{nan, Zero<Float>(), Zero<Float>(), Zero<Float>()}
      };
      const RayCast rayCast{ray, Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(100)};
      FacetIntersection intersection{};

      const auto distance = sphere.findNearestIntersection(rayCast, nullptr, intersection);

      Assert::AreEqual(static_cast<Float>(100), distance, L"NaN direction should miss", LINE_INFO());
    }

    TEST_METHOD(findNearestIntersectionInfinityOriginMisses) {
      const Sphere sphere{Zero<Float4>(), One<Float>()};
      const auto inf = std::numeric_limits<Float>::infinity();
      const Ray ray{Float4{inf, inf, inf, Zero<Float>()}, OneZ<Float4>()};
      const RayCast rayCast{ray, Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(100)};
      FacetIntersection intersection{};

      const auto distance = sphere.findNearestIntersection(rayCast, nullptr, intersection);

      Assert::AreEqual(static_cast<Float>(100), distance, L"infinity origin should miss", LINE_INFO());
    }
  };
}
