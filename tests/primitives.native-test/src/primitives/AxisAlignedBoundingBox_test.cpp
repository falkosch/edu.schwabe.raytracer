#include "primitives_tests.h"

#include "geometry_ray_checks.h"

namespace primitives::test {
  TEST_CLASS(AxisAlignedBoundingBoxTest) {
  public:
    TEST_METHOD(signedDistanceIsTheFacesEdgesOrCorners) {
      // around (0.25, -0.25, 0.5), its half lengths (0.75, 0.5, 1)
      const AxisAlignedBoundingBox box{at(-0.5, -0.75, -0.5), at(1, 0.25, 1.5)};
      assertDistance(-Half<Float>(), signedDistance(box, at(0.25, -0.25, 0.5)), L"the center");
      assertDistance(static_cast<Float>(-0.25), signedDistance(box, at(0.75, -0.25, 0.5)), L"inside");
      assertDistance(Zero<Float>(), signedDistance(box, at(0, 0.25, 1)), L"on a face");
      assertDistance(Two<Float>(), signedDistance(box, at(3, 0, 0)), L"before a face");
      assertDistance(static_cast<Float>(5), signedDistance(box, at(4, 4.25, 0)), L"beyond an edge");
      assertDistance(static_cast<Float>(3), signedDistance(box, at(-1.5, 2.25, 3.5)), L"beyond a corner");
      const auto point = at(0.3, 2.5, 3.6);
      Assert::AreEqual(
          signedDistance(box, point), signedDistance(box, replaceW(point, static_cast<Float>(7))),
          L"whatever the point's w", LINE_INFO()
      );
      const GeometryProbe::Distance distance = [=](const Float4 &where) { return signedDistance(box, where); };
      assertUnitGradient(distance, at(0.6, -0.2, 0.4), L"inside");
      assertUnitGradient(distance, at(2, 3, 0.4), L"beyond an edge");
      assertUnitGradient(distance, at(-2, 3, -1.5), L"beyond a corner");
    }

    TEST_METHOD(matchesItsSignedDistance) {
      const AxisAlignedBoundingBox box{at(-0.5, -1, -0.7), at(1, 0.4, 0.9)};
      assertMatchesSignedDistance({
          box, [=](const Float4 &point) { return signedDistance(box, point); },
          [=](const RayCast &rayCast, const Size2::ValueType originId) {
            return GeometryProbe::Hit{nearestIntersection(rayCast, box, originId), Zero<Float4>()};
          },
          [=](const Ray &ray) { return crossings(ray, box); }, GeometryProbe::Gradient::None
      });
    }

    TEST_METHOD(constructsDefault) {
      const AxisAlignedBoundingBox box{};
      Assert::AreEqual(std::numeric_limits<Float>::max(), x(box.minimum), L"minimum x should be FLT_MAX", LINE_INFO());
      Assert::AreEqual(std::numeric_limits<Float>::max(), y(box.minimum), L"minimum y should be FLT_MAX", LINE_INFO());
      Assert::AreEqual(std::numeric_limits<Float>::max(), z(box.minimum), L"minimum z should be FLT_MAX", LINE_INFO());
      Assert::AreEqual(
          std::numeric_limits<Float>::lowest(), x(box.maximum), L"maximum x should be FLT_LOWEST", LINE_INFO()
      );
      Assert::AreEqual(
          std::numeric_limits<Float>::lowest(), y(box.maximum), L"maximum y should be FLT_LOWEST", LINE_INFO()
      );
      Assert::AreEqual(
          std::numeric_limits<Float>::lowest(), z(box.maximum), L"maximum z should be FLT_LOWEST", LINE_INFO()
      );
    }

    TEST_METHOD(constructsFromTwoPoints) {
      const Float4 a{static_cast<Float>(3), One<Float>(), Two<Float>(), Zero<Float>()};
      const Float4 b{One<Float>(), static_cast<Float>(3), Zero<Float>(), Zero<Float>()};
      const AxisAlignedBoundingBox box{a, b};
      const Float4 expectedMin{One<Float>(), One<Float>(), Zero<Float>(), Zero<Float>()};
      const Float4 expectedMax{static_cast<Float>(3), static_cast<Float>(3), Two<Float>(), Zero<Float>()};
      Assert::IsTrue(allTrue(box.minimum == expectedMin), L"minimum should be component-wise min", LINE_INFO());
      Assert::IsTrue(allTrue(box.maximum == expectedMax), L"maximum should be component-wise max", LINE_INFO());
    }

    TEST_METHOD(computesExtents) {
      const AxisAlignedBoundingBox box{
          Zero<Float4>(), Float4{Two<Float>(), static_cast<Float>(4), static_cast<Float>(6), Zero<Float>()}
      };
      const Float4 expected{Two<Float>(), static_cast<Float>(4), static_cast<Float>(6), Zero<Float>()};
      Assert::IsTrue(allTrue(extents(box) == expected), L"extents should be max - min", LINE_INFO());
    }

    TEST_METHOD(computesHalfLengths) {
      const AxisAlignedBoundingBox box{
          Zero<Float4>(), Float4{Two<Float>(), static_cast<Float>(4), static_cast<Float>(6), Zero<Float>()}
      };
      const Float4 expected{One<Float>(), Two<Float>(), static_cast<Float>(3), Zero<Float>()};
      Assert::IsTrue(allTrue(halfLengths(box) == expected), L"halfLengths should be extents / 2", LINE_INFO());
    }

    TEST_METHOD(computesCenter) {
      const AxisAlignedBoundingBox box{
          Zero<Float4>(), Float4{Two<Float>(), static_cast<Float>(4), static_cast<Float>(6), Zero<Float>()}
      };
      const Float4 expected{One<Float>(), Two<Float>(), static_cast<Float>(3), Zero<Float>()};
      Assert::IsTrue(allTrue(center(box) == expected), L"center should be halfLengths + min", LINE_INFO());
    }

    TEST_METHOD(computesSurfaceArea) {
      const AxisAlignedBoundingBox box{
          Zero<Float4>(), Float4{Two<Float>(), static_cast<Float>(3), static_cast<Float>(4), Zero<Float>()}
      };
      // 2*(2*3 + 2*4 + 3*4) = 2*26 = 52
      Assert::AreEqual(
          static_cast<Float>(52), surfaceArea(box), L"surfaceArea should be 2*(xy + xz + yz)", LINE_INFO()
      );
    }

    TEST_METHOD(extendsByPoint) {
      const AxisAlignedBoundingBox box{Zero<Float4>(), zeroW(One<Float4>())};
      const Float4 point{NegativeOne<Float>(), Two<Float>(), Zero<Float>(), Zero<Float>()};
      const auto extended = extendBy(box, point);
      Assert::AreEqual(NegativeOne<Float>(), x(extended.minimum), L"minimum x should be extended to -1", LINE_INFO());
      Assert::AreEqual(Zero<Float>(), y(extended.minimum), L"minimum y should remain 0", LINE_INFO());
      Assert::AreEqual(Zero<Float>(), z(extended.minimum), L"minimum z should remain 0", LINE_INFO());
      Assert::AreEqual(One<Float>(), x(extended.maximum), L"maximum x should remain 1", LINE_INFO());
      Assert::AreEqual(Two<Float>(), y(extended.maximum), L"maximum y should be extended to 2", LINE_INFO());
      Assert::AreEqual(One<Float>(), z(extended.maximum), L"maximum z should remain 1", LINE_INFO());
    }

    TEST_METHOD(extendsByBox) {
      const AxisAlignedBoundingBox a{Zero<Float4>(), zeroW(One<Float4>())};
      const AxisAlignedBoundingBox b{zeroW(NegativeOne<Float4>()), zeroW(Half<Float4>())};
      const auto united = extendBy(a, b);
      const Float4 expectedMin{zeroW(NegativeOne<Float4>())};
      const Float4 expectedMax{zeroW(One<Float4>())};
      Assert::IsTrue(allTrue(united.minimum == expectedMin), L"union minimum should be component-wise min", LINE_INFO());
      Assert::IsTrue(allTrue(united.maximum == expectedMax), L"union maximum should be component-wise max", LINE_INFO());
    }

    TEST_METHOD(clampsToOther) {
      const AxisAlignedBoundingBox a{zeroW(NegativeTwo<Float4>()), zeroW(Two<Float4>())};
      const AxisAlignedBoundingBox b{zeroW(NegativeOne<Float4>()), zeroW(One<Float4>())};
      const auto clamped = clamp(a, b);
      const Float4 expectedMin{zeroW(NegativeOne<Float4>())};
      const Float4 expectedMax{zeroW(One<Float4>())};
      Assert::IsTrue(
          allTrue(clamped.minimum == expectedMin), L"clamped minimum should match clamp box min", LINE_INFO()
      );
      Assert::IsTrue(
          allTrue(clamped.maximum == expectedMax), L"clamped maximum should match clamp box max", LINE_INFO()
      );
    }

    TEST_METHOD(overlapsPoint) {
      // overlaps(box, point) returns true when min >= point AND max <= point for xyz,
      // i.e. the box is "contained within" the point (degenerate check).
      // A point equal to both min and max of a zero-extent box satisfies this.
      const AxisAlignedBoundingBox zeroBox{zeroW(One<Float4>()), zeroW(One<Float4>())};
      Assert::IsTrue(overlaps(zeroBox, zeroW(One<Float4>())), L"point at zero-extent box should overlap", LINE_INFO());
      Assert::IsFalse(overlaps(zeroBox, Zero<Float4>()), L"different point should not overlap", LINE_INFO());
    }

    TEST_METHOD(overlapsOtherBox) {
      const AxisAlignedBoundingBox a{Zero<Float4>(), zeroW(Two<Float4>())};
      const AxisAlignedBoundingBox b{zeroW(One<Float4>()), zeroW(Float4(static_cast<Float>(3)))};
      const AxisAlignedBoundingBox c{zeroW(Float4(static_cast<Float>(5))), zeroW(Float4(static_cast<Float>(6)))};
      Assert::IsTrue(overlaps(a, b), L"overlapping boxes should return true", LINE_INFO());
      Assert::IsFalse(overlaps(a, c), L"disjoint boxes should return false", LINE_INFO());
    }

    TEST_METHOD(overlapsRayHit) {
      const Ray ray{Float4{Zero<Float>(), Zero<Float>(), static_cast<Float>(-5), Zero<Float>()}, OneZ<Float4>()};
      const RayCast rayCast{ray, Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(100)};
      const AxisAlignedBoundingBox box{zeroW(NegativeOne<Float4>()), zeroW(One<Float4>())};
      Assert::IsTrue(overlaps(rayCast, box), L"ray aimed at box should overlap", LINE_INFO());
    }

    TEST_METHOD(overlapsRayMiss) {
      const Ray ray{Float4{Zero<Float>(), Zero<Float>(), static_cast<Float>(-5), Zero<Float>()}, OneY<Float4>()};
      const RayCast rayCast{ray, Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(100)};
      const AxisAlignedBoundingBox box{zeroW(NegativeOne<Float4>()), zeroW(One<Float4>())};
      Assert::IsFalse(overlaps(rayCast, box), L"ray aimed away should not overlap", LINE_INFO());
    }

    TEST_METHOD(overlapsWithinAReachOfItsOwn) {
      const Ray ray{Float4{Zero<Float>(), Zero<Float>(), static_cast<Float>(-5), Zero<Float>()}, OneZ<Float4>()};
      const RayCast rayCast{ray, Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(4)};
      const AxisAlignedBoundingBox box{zeroW(NegativeOne<Float4>()), zeroW(One<Float4>())};
      Assert::IsFalse(overlaps(rayCast, box), L"the ray ends where it enters the box", LINE_INFO());
      Assert::IsTrue(overlapsWithin(rayCast, box, static_cast<Float>(4.5)), L"a longer reach", LINE_INFO());
      Assert::IsFalse(overlapsWithin(rayCast, box, static_cast<Float>(3.5)), L"a shorter reach", LINE_INFO());
      Assert::IsTrue(
          overlapsWithin(rayCast, box, std::numeric_limits<Float>::infinity()), L"an unlimited reach", LINE_INFO()
      );

      const Ray inside{Zero<Float4>(), OneZ<Float4>()};
      const RayCast insideCast{inside, Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(0.5)};
      Assert::IsTrue(overlapsWithin(insideCast, box, static_cast<Float>(0.5)), L"from inside", LINE_INFO());

      const Ray away{Float4{Zero<Float>(), Zero<Float>(), static_cast<Float>(-5), Zero<Float>()}, OneY<Float4>()};
      const RayCast awayCast{away, Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(100)};
      Assert::IsFalse(overlapsWithin(awayCast, box, static_cast<Float>(1000)), L"aimed away", LINE_INFO());
    }

    TEST_METHOD(computesNearestIntersectionHit) {
      const Ray ray{Float4{Zero<Float>(), Zero<Float>(), static_cast<Float>(-5), Zero<Float>()}, OneZ<Float4>()};
      const RayCast rayCast{ray, Zero<Float4::VectorBoolType>(), Size2(0, 1), static_cast<Float>(100)};
      const AxisAlignedBoundingBox box{zeroW(NegativeOne<Float4>()), zeroW(One<Float4>())};
      const Float distance = nearestIntersection(rayCast, box, Zero<Size2::ValueType>());
      Assert::AreEqual(static_cast<Float>(4), distance, L"nearest intersection should be at distance 4", LINE_INFO());
    }

    TEST_METHOD(computesNearestIntersectionMiss) {
      const Ray ray{Float4{Zero<Float>(), Zero<Float>(), static_cast<Float>(-5), Zero<Float>()}, OneY<Float4>()};
      const RayCast rayCast{ray, Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(100)};
      const AxisAlignedBoundingBox box{zeroW(NegativeOne<Float4>()), zeroW(One<Float4>())};
      const Float distance = nearestIntersection(rayCast, box, Zero<Size2::ValueType>());
      Assert::AreEqual(
          static_cast<Float>(100), distance, L"missed intersection should return maxDistance", LINE_INFO()
      );
    }

    // A ray along an axis in the plane of a face (or of two: along an edge) has a direction of 0 across the face's slab
    // and starts in the plane: (0 - 0) / 0. The face belongs to the box, whichever way the ray runs and whichever sign
    // the zeros have; just outside of it, the ray misses.
    TEST_METHOD(raysInFacePlanesMeetTheBox) {
      const AxisAlignedBoundingBox box{
          Float4{NegativeOne<Float>(), Two<Float>(), static_cast<Float>(-4), One<Float>()},
          Float4{Half<Float>(), static_cast<Float>(3), NegativeTwo<Float>(), One<Float>()}
      };
      const AxisAlignedBoundingBox missed{oneW(Float4(static_cast<Float>(50))), oneW(Float4(static_cast<Float>(51)))};
      // a coordinate across the ray's axis: where on or beside the box, and whether that meets it
      const auto across = [&box](const int axis, const int place) {
        const auto minimum = box.minimum[axis], maximum = box.maximum[axis];
        const auto infinity = std::numeric_limits<Float>::infinity();
        switch (place) {
        case 0: return minimum;
        case 1: return maximum;
        case 2: return Half<Float>() * (minimum + maximum);
        case 3: return std::nextafter(minimum, -infinity);
        default: return std::nextafter(maximum, infinity);
        }
      };
      for (auto axis = 0; axis < 3; ++axis) {
        const auto second = (axis + 1) % 3, third = (axis + 2) % 3;
        for (auto secondPlace = 0; secondPlace < 5; ++secondPlace) {
          for (auto thirdPlace = 0; thirdPlace < 5; ++thirdPlace) {
            for (const auto sign : {One<Float>(), NegativeOne<Float>()}) {
              for (auto zeros = 0; zeros < 4; ++zeros) {
                auto origin = OneW<Float4>(), direction = Zero<Float4>();
                origin[axis] = sign > Zero<Float>() ? box.minimum[axis] - static_cast<Float>(3)
                                                    : box.maximum[axis] + static_cast<Float>(3);
                origin[second] = across(second, secondPlace);
                origin[third] = across(third, thirdPlace);
                direction[axis] = sign;
                direction[second] = zeros & 1 ? NegativeZero<Float>() : Zero<Float>();
                direction[third] = zeros & 2 ? NegativeZero<Float>() : Zero<Float>();
                const RayCast rayCast{
                    Ray{origin, direction}, Zero<Float4::VectorBoolType>(), Size2(0, 1), static_cast<Float>(100)
                };
                const auto meets = secondPlace < 3 && thirdPlace < 3;
                const auto message = L"axis " + std::to_wstring(axis) + L", places " + std::to_wstring(secondPlace) +
                                     L" and " + std::to_wstring(thirdPlace) + L", sign " + std::to_wstring(sign) +
                                     L", zeros " + std::to_wstring(zeros);

                Assert::AreEqual(meets, overlaps(rayCast, box), message.c_str(), LINE_INFO());
                Assert::AreEqual(
                    meets ? static_cast<Float>(3) : static_cast<Float>(100),
                    nearestIntersection(rayCast, box, Zero<Size2::ValueType>()), message.c_str(), LINE_INFO()
                );
                auto entryDistances = Zero<Float4>();
                const auto first = isNegative(overlaps(rayCast, box, missed, entryDistances));
                Assert::AreEqual(meets ? static_cast<Int>(0b0011) : Zero<Int>(), first, message.c_str(), LINE_INFO());
                if (meets) {
                  Assert::AreEqual(static_cast<Float>(3), x(entryDistances), message.c_str(), LINE_INFO());
                }
                const auto last = isNegative(overlaps(rayCast, missed, box, entryDistances));
                Assert::AreEqual(meets ? static_cast<Int>(0b1100) : Zero<Int>(), last, message.c_str(), LINE_INFO());

                // from inside of the box or its face
                origin[axis] = Half<Float>() * (box.minimum[axis] + box.maximum[axis]);
                const RayCast inside{
                    Ray{origin, direction}, Zero<Float4::VectorBoolType>(), Size2(0, 1), static_cast<Float>(100)
                };
                Assert::AreEqual(meets, overlaps(inside, box), message.c_str(), LINE_INFO());
                Assert::AreEqual(
                    meets ? Half<Float>() * (box.maximum[axis] - box.minimum[axis]) : static_cast<Float>(100),
                    nearestIntersection(inside, box, Zero<Size2::ValueType>()), message.c_str(), LINE_INFO()
                );
              }
            }
          }
        }
      }
    }
  };
}
