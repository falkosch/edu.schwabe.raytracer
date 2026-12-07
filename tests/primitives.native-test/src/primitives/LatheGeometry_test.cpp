#include "primitives_tests.h"

#include "geometry_ray_checks.h"

#include <array>
#include <cmath>
#include <memory>
#include <vector>

namespace primitives::test {
  TEST_CLASS(LatheGeometryTest) {
    using Profile = std::vector<std::array<double, 2>>;

    // A hollow vase: up the outside, over the rim and down the inside to its bottom on the axis
    static Profile vase() {
      return {{0, -1},     {0.5, -1},  {0.6, -0.6}, {0.8, 0},   {0.5, 0.6},   {0.3, 0.8}, {0.35, 1},
              {0.3, 1},    {0.25, 0.8}, {0.45, 0.6}, {0.7, 0},   {0.5, -0.6}, {0.4, -0.9}, {0, -0.9}};
    }

    // A barrel, its ends off the axis: closed by level caps
    static Profile barrel() { return {{0.5, -1}, {1, 0}, {0.5, 1}}; }

    // A profile that crosses itself between two of its points' heights
    static Profile crossing() { return {{0, -1}, {1, -1}, {0.4, 0.6}, {0.4, -0.4}, {0.9, 1}}; }

    static std::shared_ptr<const LatheGeometry> latheOf(const Profile &profile) {
      std::vector<Float2> points;
      for (const auto &[radius, height] : profile) {
        points.emplace_back(static_cast<Float>(radius), static_cast<Float>(height));
      }
      return std::make_shared<const LatheGeometry>(points);
    }

    // The lathe has no normals of its own: the segments' smoothed ones are raytracing's
    static GeometryProbe probeOf(const std::shared_ptr<const LatheGeometry> &lathe) {
      return {
          bounding(*lathe), [=](const Float4 &point) { return signedDistance(*lathe, point); },
          [=](const RayCast &rayCast, const Size2::ValueType originId) {
            return GeometryProbe::Hit{nearestIntersection(rayCast, *lathe, originId).distance, Zero<Float4>()};
          },
          {}, GeometryProbe::Gradient::None
      };
    }

  public:
    TEST_METHOD(signedDistanceIsTheProfilesInTheMeridianPlane) {
      // a cylinder: its side's segment, closed by caps
      const auto cylinder = latheOf({{1, -1}, {1, 1}});
      assertDistance(NegativeOne<Float>(), signedDistance(*cylinder, at(0, 0, 0)), L"the center");
      assertDistance(-Half<Float>(), signedDistance(*cylinder, at(0.3, 0, -0.4)), L"inside, nearest to the side");
      assertDistance(static_cast<Float>(-0.25), signedDistance(*cylinder, at(0.1, -0.75, 0)), L"above the bottom");
      assertDistance(Zero<Float>(), signedDistance(*cylinder, at(0.6, 0.3, 0.8)), L"on the side");
      assertDistance(Two<Float>(), signedDistance(*cylinder, at(0.2, 3, 0.1)), L"above the top");
      assertDistance(static_cast<Float>(5), signedDistance(*cylinder, at(0, -5, 4)), L"beyond the bottom's rim");

      const auto wide = latheOf(barrel());
      assertDistance(
          static_cast<Float>(-1.0 / std::sqrt(1.25)), signedDistance(*wide, at(0, 0, 0)),
          L"the barrel's center, from its leaning sides"
      );
      assertDistance(static_cast<Float>(3), signedDistance(*wide, at(0, 0, -4)), L"beside its widest ring");
    }

    TEST_METHOD(signedDistanceFollowsTheEvenOddRule) {
      // the vase is hollow: its wall between the outside and the inside, its bottom 0.1 thick
      const auto hollow = latheOf(vase());
      Assert::IsTrue(signedDistance(*hollow, at(0, 0, 0)) > Zero<Float>(), L"in the vase", LINE_INFO());
      Assert::IsTrue(signedDistance(*hollow, at(0.75, 0, 0)) < Zero<Float>(), L"in its wall", LINE_INFO());
      assertDistance(static_cast<Float>(-0.05), signedDistance(*hollow, at(0.1, -0.95, 0)), L"in its bottom");
      assertDistance(static_cast<Float>(0.4), signedDistance(*hollow, at(0, -0.5, 0)), L"above its bottom");
      Assert::IsTrue(signedDistance(*hollow, at(0.9, 0, 0)) > Zero<Float>(), L"beside it", LINE_INFO());

      // where the profile crosses itself, what it encloses twice is outside
      const auto crossed = latheOf(crossing());
      Assert::IsTrue(signedDistance(*crossed, at(0.2, 0, 0)) < Zero<Float>(), L"enclosed once", LINE_INFO());
      Assert::IsTrue(signedDistance(*crossed, at(0.5, 0, 0)) > Zero<Float>(), L"enclosed twice", LINE_INFO());

      const LatheGeometry none{std::vector<Float2>{}};
      Assert::AreEqual(Infinity<Float>(), signedDistance(none, at(0, 0, 0)), L"without a surface", LINE_INFO());
    }

    TEST_METHOD(signedDistanceIsExact) {
      const auto probe = probeOf(latheOf(vase()));
      assertUnitGradient(probe.distance, at(0.62, 0.3, 0.11), L"in the wall");
      assertUnitGradient(probe.distance, at(0.1, 0.1, 0.2), L"in the vase");
      assertUnitGradient(probe.distance, at(2, 0.4, -1), L"beside it");
      assertUnitGradient(probe.distance, at(0.2, 3, 0.1), L"above it");
    }

    TEST_METHOD(matchesItsSignedDistance) {
      for (const auto &profile : {vase(), barrel(), crossing()}) {
        assertMatchesSignedDistance(probeOf(latheOf(profile)));
      }
    }
  };
}
