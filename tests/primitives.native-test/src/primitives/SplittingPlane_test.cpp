#include "primitives_tests.h"

namespace primitives::test {
  TEST_CLASS(SplittingPlaneTest) {
  public:
    TEST_METHOD(constructsDefault) {
      const SplittingPlane plane{};
      Assert::IsTrue(
          allTrue(plane.normalDistance == OneZ<Float4>()), L"default normalDistance should be (0,0,1,0)", LINE_INFO()
      );
    }

    TEST_METHOD(constructsFromNormalDistance) {
      const Float4 nd{Zero<Float>(), One<Float>(), Zero<Float>(), static_cast<Float>(5)};
      const SplittingPlane plane{nd};
      Assert::IsTrue(allTrue(plane.normalDistance == nd), L"normalDistance should be stored as-is", LINE_INFO());
    }

    TEST_METHOD(constructsFromOriginAndNormal) {
      const Float4 origin{Zero<Float>(), Zero<Float>(), static_cast<Float>(5), Zero<Float>()};
      const Float4 normal{OneZ<Float4>()};
      const SplittingPlane plane{origin, normal};
      Assert::AreEqual(Zero<Float>(), x(plane.normalDistance), L"normal x should be 0", LINE_INFO());
      Assert::AreEqual(Zero<Float>(), y(plane.normalDistance), L"normal y should be 0", LINE_INFO());
      Assert::AreEqual(One<Float>(), z(plane.normalDistance), L"normal z should be 1", LINE_INFO());
      Assert::AreEqual(static_cast<Float>(-5), w(plane.normalDistance), L"the origin lies on it", LINE_INFO());
      const RayCast ray{
          Ray{OneW<Float4>(), OneZ<Float4>()}, Zero<Float4::VectorBoolType>(), Size2(0, 1), static_cast<Float>(100)
      };
      Assert::AreEqual(static_cast<Float>(5), nearestIntersection(ray, plane, 0), L"where a ray meets it", LINE_INFO());
    }

    TEST_METHOD(overlapsBoxTrue) {
      const SplittingPlane plane{OneZ<Float4>()};
      const AxisAlignedBoundingBox box{
          zeroW(NegativeOne<Float4>()), zeroW(One<Float4>())
      };
      Assert::IsTrue(overlaps(box, plane), L"box straddling plane should overlap", LINE_INFO());
    }

    TEST_METHOD(overlapsBoxFalse) {
      const SplittingPlane plane{OneZ<Float4>()};
      const AxisAlignedBoundingBox box{
          zeroW(Two<Float4>()), zeroW(Float4(static_cast<Float>(3)))
      };
      Assert::IsFalse(overlaps(box, plane), L"box entirely on one side should not overlap", LINE_INFO());
    }

    TEST_METHOD(overlapsRayHit) {
      const SplittingPlane plane{OneZ<Float4>()};
      const Float4 origin{Zero<Float>(), Zero<Float>(), static_cast<Float>(-5), Zero<Float>()};
      const Float4 direction{OneZ<Float4>()};
      const Ray ray{origin, direction};
      const RayCast rayCast{ray, Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(100)};
      Assert::IsTrue(overlaps(rayCast, plane), L"ray aimed at plane should overlap", LINE_INFO());
    }

    TEST_METHOD(overlapsRayMiss) {
      const SplittingPlane plane{OneZ<Float4>()};
      const Float4 origin{Zero<Float>(), Zero<Float>(), static_cast<Float>(-5), Zero<Float>()};
      const Float4 direction{OneX<Float4>()};
      const Ray ray{origin, direction};
      const RayCast rayCast{ray, Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(100)};
      Assert::IsFalse(overlaps(rayCast, plane), L"ray parallel to plane should not overlap", LINE_INFO());
    }

    TEST_METHOD(computesNearestIntersectionHit) {
      const SplittingPlane plane{OneZ<Float4>()};
      const Float4 origin{Zero<Float>(), Zero<Float>(), static_cast<Float>(-5), Zero<Float>()};
      const Float4 direction{OneZ<Float4>()};
      const Ray ray{origin, direction};
      const RayCast rayCast{ray, Zero<Float4::VectorBoolType>(), Size2(0, 1), static_cast<Float>(100)};
      const auto t = nearestIntersection(rayCast, plane, 0);
      Assert::AreEqual(static_cast<Float>(5), t, static_cast<Float>(0.001), L"distance should be 5.0", LINE_INFO());
    }

    TEST_METHOD(computesNearestIntersectionMiss) {
      // Ray aimed away from plane — should miss
      const SplittingPlane plane{OneZ<Float4>()};
      const Float4 origin{Zero<Float>(), Zero<Float>(), static_cast<Float>(-5), Zero<Float>()};
      const Float4 direction{OneY<Float4>()};
      const Ray ray{origin, direction};
      const RayCast rayCast{ray, Zero<Float4::VectorBoolType>(), Size2(0, 1), static_cast<Float>(100)};
      const auto t = nearestIntersection(rayCast, plane, 0);
      Assert::IsTrue(t >= rayCast.maxDistance, L"parallel ray should not produce nearer intersection", LINE_INFO());
    }
  };
}
