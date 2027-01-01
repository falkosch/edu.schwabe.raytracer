#include "primitives_tests.h"

namespace primitives::test {
  TEST_CLASS(RayCastTest) {
  public:
    TEST_METHOD(constructsDefault) {
      const RayCast rayCast{};
      Assert::AreEqual(std::numeric_limits<Float>::max(), rayCast.maxDistance, L"maxDistance should be FLT_MAX", LINE_INFO());
    }

    TEST_METHOD(constructsWithParameters) {
      const Float4 origin{OneX<Float4>()};
      const Float4 direction{OneY<Float4>()};
      const Ray ray{origin, direction};
      const auto cullingMask = Zero<Float4::VectorBoolType>();
      const Size2 originIds{10, 20};
      const auto maxDist = static_cast<Float>(100);

      const RayCast rayCast{ray, cullingMask, originIds, maxDist};

      Assert::IsTrue(allTrue(rayCast.ray.origin == origin), L"origin should match", LINE_INFO());
      Assert::IsTrue(allTrue(rayCast.ray.direction == direction), L"direction should match", LINE_INFO());
      Assert::AreEqual(maxDist, rayCast.maxDistance, L"maxDistance should match", LINE_INFO());
    }

    TEST_METHOD(detectsBackfaceCulling) {
      const Ray ray{};
      const auto cullingMask = MaskX<Float4::VectorBoolType>();
      const RayCast rayCast{ray, cullingMask, Zero<Size2>(), std::numeric_limits<Float>::max()};

      Assert::IsTrue(backfaceCulled(rayCast), L"should detect backface culling", LINE_INFO());
      Assert::IsFalse(frontfaceCulled(rayCast), L"should not detect frontface culling", LINE_INFO());
    }

    TEST_METHOD(detectsFrontfaceCulling) {
      const Ray ray{};
      const auto cullingMask = MaskY<Float4::VectorBoolType>();
      const RayCast rayCast{ray, cullingMask, Zero<Size2>(), std::numeric_limits<Float>::max()};

      Assert::IsTrue(frontfaceCulled(rayCast), L"should detect frontface culling", LINE_INFO());
      Assert::IsFalse(backfaceCulled(rayCast), L"should not detect backface culling", LINE_INFO());
    }

    TEST_METHOD(detectsNotCulled) {
      const Ray ray{};
      const auto cullingMask = Zero<Float4::VectorBoolType>();
      const RayCast rayCast{ray, cullingMask, Zero<Size2>(), std::numeric_limits<Float>::max()};

      Assert::IsTrue(notCulled(rayCast), L"should detect no culling", LINE_INFO());
    }

    TEST_METHOD(detectsSelfOcclusion) {
      const Ray ray{};
      const Size2 originIds{10, 20};
      const RayCast rayCast{ray, Zero<Float4::VectorBoolType>(), originIds, std::numeric_limits<Float>::max()};

      Assert::IsTrue(selfOcclusion(rayCast, 20), L"should detect self occlusion when y matches", LINE_INFO());
    }

    TEST_METHOD(detectsNotSelfOcclusion) {
      const Ray ray{};
      const Size2 originIds{10, 20};
      const RayCast rayCast{ray, Zero<Float4::VectorBoolType>(), originIds, std::numeric_limits<Float>::max()};

      Assert::IsFalse(selfOcclusion(rayCast, 99), L"should not detect self occlusion when y differs", LINE_INFO());
    }

    TEST_METHOD(detectsOutOfReach) {
      const Ray ray{};
      const RayCast rayCast{ray, Zero<Float4::VectorBoolType>(), Zero<Size2>(), static_cast<Float>(10)};

      Assert::IsTrue(
          outOfReach(rayCast, static_cast<Float>(10)), L"t == maxDistance should be out of reach", LINE_INFO()
      );
      Assert::IsTrue(
          outOfReach(rayCast, static_cast<Float>(15)), L"t > maxDistance should be out of reach", LINE_INFO()
      );
    }

    TEST_METHOD(detectsInReach) {
      const Ray ray{};
      const RayCast rayCast{ray, Zero<Float4::VectorBoolType>(), Zero<Size2>(), static_cast<Float>(10)};

      Assert::IsFalse(outOfReach(rayCast, static_cast<Float>(5)), L"t < maxDistance should be in reach", LINE_INFO());
    }

    TEST_METHOD(detectsOutOfReachPerLane) {
      // The Float4 and Float8 overloads decide alike per lane, NaN distances and a NaN maxDistance included.
      const auto nan = std::numeric_limits<Float>::quiet_NaN();
      const Ray ray{};
      const Float8 distances{static_cast<Float>(5), static_cast<Float>(10),   static_cast<Float>(15),    nan,
                             NegativeOne<Float>(),  static_cast<Float>(9.99), static_cast<Float>(10.01), Zero<Float>()};
      for (const auto maxDistance : {static_cast<Float>(10), nan}) {
        const RayCast rayCast{ray, Zero<Float4::VectorBoolType>(), Zero<Size2>(), maxDistance};
        const auto lanes = isNegative(outOfReach(rayCast, distances));
        const auto lo = isNegative(outOfReach(rayCast, Float4{distances[0], distances[1], distances[2], distances[3]}));
        const auto hi = isNegative(outOfReach(rayCast, Float4{distances[4], distances[5], distances[6], distances[7]}));
        Assert::AreEqual(lo | (hi << 4), lanes, L"Float8 lanes match the Float4 overload", LINE_INFO());
      }
      const RayCast rayCast{ray, Zero<Float4::VectorBoolType>(), Zero<Size2>(), static_cast<Float>(10)};
      Assert::AreEqual(
          static_cast<Int>(0b0100'1110), isNegative(outOfReach(rayCast, distances)), L"out of reach lanes", LINE_INFO()
      );
    }

    TEST_METHOD(computesFarPoint) {
      const Float4 origin{OneX<Float4>()};
      const Float4 direction{OneY<Float4>()};
      const Ray ray{origin, direction};
      const RayCast rayCast{ray, Zero<Float4::VectorBoolType>(), Zero<Size2>(), static_cast<Float>(5)};

      const Float4 expected{One<Float>(), static_cast<Float>(5), Zero<Float>(), Zero<Float>()};
      const Float4 actual = farPoint(rayCast);
      Assert::IsTrue(allTrue(actual == expected), L"farPoint should be origin + direction * maxDistance", LINE_INFO());
    }

    TEST_METHOD(hasNoWidthByDefault) {
      const RayCast none{};
      Assert::IsFalse(hasWidth(none), L"a default ray", LINE_INFO());
      const RayCast rayCast{Ray{}, Zero<Float4::VectorBoolType>(), Zero<Size2>(), static_cast<Float>(10)};
      Assert::IsFalse(hasWidth(rayCast), L"a ray", LINE_INFO());
      Assert::AreEqual(Zero<Float>(), widthAt(rayCast, static_cast<Float>(5)), L"nowhere", LINE_INFO());
    }

    TEST_METHOD(widthGrowsAlongTheRay) {
      RayCast rayCast{Ray{}, Zero<Float4::VectorBoolType>(), Zero<Size2>(), static_cast<Float>(10)};
      rayCast.width = Half<Float>();
      rayCast.spread = static_cast<Float>(0.25);
      Assert::IsTrue(hasWidth(rayCast), L"by its width", LINE_INFO());
      Assert::AreEqual(Half<Float>(), widthAt(rayCast, Zero<Float>()), L"at its origin", LINE_INFO());
      Assert::AreEqual(static_cast<Float>(1.5), widthAt(rayCast, static_cast<Float>(4)), L"further on", LINE_INFO());

      // a primary ray starts as a point
      rayCast.width = Zero<Float>();
      Assert::IsTrue(hasWidth(rayCast), L"by its spread alone", LINE_INFO());
      // one that narrows is wide again behind the point where it meets
      rayCast.width = One<Float>();
      rayCast.spread = NegativeOne<Float>();
      Assert::AreEqual(Two<Float>(), widthAt(rayCast, static_cast<Float>(3)), L"behind its focus", LINE_INFO());
    }

    // An object scaled by a half has twice the ray's width and distances in its space: the share of what the ray covers
    // of it is the same
    TEST_METHOD(widthFollowsTheObjectsScale) {
      RayCast rayCast{
          Ray{OneW<Float4>(), OneZ<Float4>()}, Zero<Float4::VectorBoolType>(), Zero<Size2>(), static_cast<Float>(10)
      };
      rayCast.width = Half<Float>();
      rayCast.spread = static_cast<Float>(0.25);
      const auto two = Two<Float>();
      const MFloat4x4 twice{
          Float4(two, Zero<Float>(), Zero<Float>(), Zero<Float>()),
          Float4(Zero<Float>(), two, Zero<Float>(), Zero<Float>()),
          Float4(Zero<Float>(), Zero<Float>(), two, Zero<Float>()), OneW<Float4>()
      };
      const auto inObject = toObjectSpace(rayCast, twice);
      const auto t = static_cast<Float>(4);
      Assert::AreEqual(two * rayCast.maxDistance, inObject.maxDistance, static_cast<Float>(1e-4), L"far", LINE_INFO());
      Assert::AreEqual(
          two * widthAt(rayCast, t), widthAt(inObject, two * t), static_cast<Float>(1e-5), L"scaled", LINE_INFO()
      );

      // eight times as long along the ray alone: as wide as before, at eight times the distance
      const auto eight = static_cast<Float>(8);
      const MFloat4x4 stretched{
          OneX<Float4>(), OneY<Float4>(), Float4(Zero<Float>(), Zero<Float>(), eight, Zero<Float>()), OneW<Float4>()
      };
      Assert::AreEqual(
          widthAt(rayCast, t), widthAt(toObjectSpace(rayCast, stretched), eight * t), static_cast<Float>(1e-5),
          L"stretched along the ray", LINE_INFO()
      );
      // four times as wide in one direction across it: the area of a circle twice as wide
      const MFloat4x4 widened{
          Float4(static_cast<Float>(4), Zero<Float>(), Zero<Float>(), Zero<Float>()), OneY<Float4>(), OneZ<Float4>(),
          OneW<Float4>()
      };
      Assert::AreEqual(
          two * widthAt(rayCast, t), widthAt(toObjectSpace(rayCast, widened), t), static_cast<Float>(1e-5),
          L"stretched across the ray", LINE_INFO()
      );
    }

    TEST_METHOD(aRayKnowsTheObjectsItIsInsideOf) {
      auto rayCast = RayCast(Ray(OneW<Float4>(), OneZ<Float4>()), Zero<Float4::VectorBoolType>(), Zero<Size2>(),
                             One<Float>());
      Assert::IsTrue(rayCast.insideIds == nullptr, L"none by default", LINE_INFO());
      const auto ids = Size4(11, 12, 0, 0);
      rayCast.insideIds = &ids;
      Assert::IsTrue(insideOf(rayCast, 11), L"the first", LINE_INFO());
      Assert::IsTrue(insideOf(rayCast, 12), L"the second", LINE_INFO());
      Assert::IsFalse(insideOf(rayCast, 13), L"another", LINE_INFO());
      // the ray in an object's space is tested by the object's form, which doesn't ask
      const MFloat4x4 identity{OneX<Float4>(), OneY<Float4>(), OneZ<Float4>(), OneW<Float4>()};
      Assert::IsTrue(toObjectSpace(rayCast, identity).insideIds == nullptr, L"in object space", LINE_INFO());
    }
  };
}
