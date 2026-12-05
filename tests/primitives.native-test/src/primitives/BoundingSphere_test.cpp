#include "primitives_tests.h"

namespace primitives::test {
  TEST_CLASS(BoundingSphereTest) {
  public:
    TEST_METHOD(constructsDefault) {
      const BoundingSphere sphere{};
      Assert::IsTrue(
          allTrue(sphere.centerRadius == OneW<Float4>()), L"default centerRadius should be (0,0,0,1)", LINE_INFO()
      );
    }

    TEST_METHOD(constructsFromCenterAndRadius) {
      const Float4 center{One<Float>(), Two<Float>(), static_cast<Float>(3), Zero<Float>()};
      const BoundingSphere sphere{center, static_cast<Float>(5)};
      Assert::AreEqual(One<Float>(), x(sphere.centerRadius), L"center x should be 1", LINE_INFO());
      Assert::AreEqual(Two<Float>(), y(sphere.centerRadius), L"center y should be 2", LINE_INFO());
      Assert::AreEqual(static_cast<Float>(3), z(sphere.centerRadius), L"center z should be 3", LINE_INFO());
      Assert::AreEqual(static_cast<Float>(5), w(sphere.centerRadius), L"radius should be 5", LINE_INFO());
    }

    TEST_METHOD(computesBoundingBox) {
      const BoundingSphere sphere{Zero<Float4>(), Two<Float>()};
      const auto box = bounding(sphere);
      Assert::AreEqual(NegativeTwo<Float>(), x(box.minimum), L"bounding min x should be -2", LINE_INFO());
      Assert::AreEqual(NegativeTwo<Float>(), y(box.minimum), L"bounding min y should be -2", LINE_INFO());
      Assert::AreEqual(NegativeTwo<Float>(), z(box.minimum), L"bounding min z should be -2", LINE_INFO());
      Assert::AreEqual(Two<Float>(), x(box.maximum), L"bounding max x should be 2", LINE_INFO());
      Assert::AreEqual(Two<Float>(), y(box.maximum), L"bounding max y should be 2", LINE_INFO());
      Assert::AreEqual(Two<Float>(), z(box.maximum), L"bounding max z should be 2", LINE_INFO());
    }

    TEST_METHOD(overlapsRayHit) {
      const Ray ray{Float4{Zero<Float>(), Zero<Float>(), static_cast<Float>(-5), Zero<Float>()}, OneZ<Float4>()};
      const RayCast rayCast{ray, Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(100)};
      const BoundingSphere sphere{Zero<Float4>(), One<Float>()};
      Assert::IsTrue(overlaps(rayCast, sphere), L"ray aimed at sphere should overlap", LINE_INFO());
    }

    TEST_METHOD(overlapsRayMiss) {
      const Ray ray{Float4{Zero<Float>(), Zero<Float>(), static_cast<Float>(-5), Zero<Float>()}, OneY<Float4>()};
      const RayCast rayCast{ray, Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(100)};
      const BoundingSphere sphere{Zero<Float4>(), One<Float>()};
      Assert::IsFalse(overlaps(rayCast, sphere), L"ray aimed away should not overlap", LINE_INFO());
    }

    TEST_METHOD(computesNearestIntersectionHit) {
      const Ray ray{Float4{Zero<Float>(), Zero<Float>(), static_cast<Float>(-5), Zero<Float>()}, OneZ<Float4>()};
      const RayCast rayCast{ray, Zero<Float4::VectorBoolType>(), Size2(0, 1), static_cast<Float>(100)};
      const BoundingSphere sphere{Zero<Float4>(), One<Float>()};
      const Float distance = nearestIntersection(rayCast, sphere, Zero<Size2::ValueType>());
      Assert::AreEqual(static_cast<Float>(4), distance, L"nearest intersection should be at distance 4", LINE_INFO());
    }

    TEST_METHOD(computesNearestIntersectionMiss) {
      const Ray ray{Float4{Zero<Float>(), Zero<Float>(), static_cast<Float>(-5), Zero<Float>()}, OneY<Float4>()};
      const RayCast rayCast{ray, Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(100)};
      const BoundingSphere sphere{Zero<Float4>(), One<Float>()};
      const Float distance = nearestIntersection(rayCast, sphere, Zero<Size2::ValueType>());
      Assert::AreEqual(
          static_cast<Float>(100), distance, L"missed intersection should return maxDistance", LINE_INFO()
      );
    }
  };
}
