#include "primitives_tests.h"

namespace primitives::test {
  TEST_CLASS(FacetEdgesTest) {
  public:
    TEST_METHOD(constructsDefault) {
      const FacetEdges edges{};
      Assert::IsTrue(allTrue(edges.edge1 == Zero<Float4>()), L"edge1 should be zero", LINE_INFO());
      Assert::IsTrue(allTrue(edges.edge2 == Zero<Float4>()), L"edge2 should be zero", LINE_INFO());
    }

    TEST_METHOD(constructsFromEdges) {
      const Float4 e1{OneX<Float4>()};
      const Float4 e2{OneY<Float4>()};
      const FacetEdges edges{e1, e2};
      Assert::IsTrue(allTrue(edges.edge1 == e1), L"edge1 should match", LINE_INFO());
      Assert::IsTrue(allTrue(edges.edge2 == e2), L"edge2 should match", LINE_INFO());
    }

    TEST_METHOD(intersectsRayMoellerHit) {
      const Float4 v0{Zero<Float4>()};
      const Float4 e1{OneX<Float4>()};
      const Float4 e2{OneY<Float4>()};
      const FacetEdges edges{e1, e2};

      const Float4 origin{static_cast<Float>(0.25), static_cast<Float>(0.25), NegativeOne<Float>(), Zero<Float>()};
      const Float4 direction{OneZ<Float4>()};
      const Ray ray{origin, direction};
      const Float4 maxDistance{static_cast<Float>(100)};

      const auto result = nearestIntersectionMoeller(v0, edges, ray, maxDistance);
      Assert::AreEqual(
          static_cast<Float>(0.25), x(result), static_cast<Float>(0.001), L"u should be ~0.25", LINE_INFO()
      );
      Assert::AreEqual(
          static_cast<Float>(0.25), y(result), static_cast<Float>(0.001), L"v should be ~0.25", LINE_INFO()
      );
      Assert::AreEqual(One<Float>(), z(result), static_cast<Float>(0.001), L"distance should be ~1.0", LINE_INFO());
    }

    TEST_METHOD(intersectsRayMoellerMiss) {
      const Float4 v0{Zero<Float4>()};
      const Float4 e1{OneX<Float4>()};
      const Float4 e2{OneY<Float4>()};
      const FacetEdges edges{e1, e2};

      const Float4 origin{static_cast<Float>(5), static_cast<Float>(5), NegativeOne<Float>(), Zero<Float>()};
      const Float4 direction{OneZ<Float4>()};
      const Ray ray{origin, direction};
      const Float4 maxDistance{static_cast<Float>(100)};

      const auto result = nearestIntersectionMoeller(v0, edges, ray, maxDistance);
      Assert::IsTrue(allTrue(result == maxDistance), L"miss should return maxDistance", LINE_INFO());
    }
  };
}
