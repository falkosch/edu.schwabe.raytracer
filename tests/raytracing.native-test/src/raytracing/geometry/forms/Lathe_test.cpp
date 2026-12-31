#include "raytracing_tests.h"

#include "form_ray_checks.h"

#include <raytracing/geometry/forms/Lathe.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <vector>

namespace raytracer::test {
  TEST_CLASS(LatheTest) {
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

    static std::vector<Float2> points(const Profile &profile) {
      std::vector<Float2> result;
      for (const auto &[radius, height] : profile) {
        result.emplace_back(static_cast<Float>(radius), static_cast<Float>(height));
      }
      return result;
    }

    // The exact signed distance of the solid of revolution: in the half-plane of the point (radius, height), from the
    // closed profile's segments off the axis, negative inside it by the even-odd rule
    static double distanceFrom(const Profile &profile, const double x, const double y, const double z) {
      Profile corners;
      if (profile.front()[0] > 0) {
        corners.push_back({0, profile.front()[1]});
      }
      corners.insert(corners.end(), profile.begin(), profile.end());
      if (profile.back()[0] > 0) {
        corners.push_back({0, profile.back()[1]});
      }
      const auto radius = std::hypot(x, z);
      auto distance = std::numeric_limits<double>::infinity();
      auto inside = false;
      for (std::size_t index = 0; index < corners.size(); ++index) {
        const auto &[r0, y0] = corners[index];
        const auto &[r1, y1] = corners[(index + 1) % corners.size()];
        if ((y0 > y) != (y1 > y) && radius < r0 + (y - y0) / (y1 - y0) * (r1 - r0)) {
          inside = !inside;
        }
        if (r0 == 0 && r1 == 0) {
          continue;
        }
        const auto alongR = r1 - r0;
        const auto alongY = y1 - y0;
        const auto share =
            std::clamp(((radius - r0) * alongR + (y - y0) * alongY) / (alongR * alongR + alongY * alongY), 0.0, 1.0);
        distance = std::min(distance, std::hypot(radius - r0 - share * alongR, y - y0 - share * alongY));
      }
      return inside ? -distance : distance;
    }

    static Float4 at(const double x, const double y, const double z) {
      return Float4(static_cast<Float>(x), static_cast<Float>(y), static_cast<Float>(z), One<Float>());
    }

  public:
    TEST_METHOD(matchesItsSignedDistance) {
      for (const auto &profile : {vase(), barrel(), crossing()}) {
        assertMatchesSignedDistance(Lathe(points(profile)), [&](const double x, const double y, const double z) {
          return distanceFrom(profile, x, y, z);
        });
      }
    }

    TEST_METHOD(boundsHoldTheProfile) {
      const Lathe lathe(points(vase()));
      const auto bounds = lathe.getBounding();
      Assert::AreEqual(static_cast<Float>(-0.8), x(bounds.minimum), L"min x", LINE_INFO());
      Assert::AreEqual(NegativeOne<Float>(), y(bounds.minimum), L"min y", LINE_INFO());
      Assert::AreEqual(static_cast<Float>(0.8), z(bounds.maximum), L"max z", LINE_INFO());
      Assert::AreEqual(One<Float>(), y(bounds.maximum), L"max y", LINE_INFO());
      Assert::AreEqual(static_cast<ASizeT>(13), lathe.getFaceCount(), L"the vase's segments", LINE_INFO());
      Assert::AreEqual(static_cast<ASizeT>(4), Lathe(points(barrel())).getFaceCount(), L"the barrel's", LINE_INFO());
    }

    TEST_METHOD(seesThroughTheVasesMouth) {
      const Lathe lathe(points(vase()));
      // down the axis onto the inside of the bottom
      const auto down = rayCast(at(0, 3, 0), -OneY<Float4>());
      Assert::AreEqual(static_cast<Float>(3.9), nearestDistance(lathe, down), static_cast<Float>(1e-5),
                       L"the inner bottom", LINE_INFO());
      assertDirection(OneY<Float4>(), nearestHit(lathe, down).surfaceNormal, L"its normal");
      SpanList spans;
      lathe.findSpans(down, spans);
      Assert::AreEqual(One<ASizeT>(), spans.count, L"the bottom's span", LINE_INFO());
      Assert::AreEqual(static_cast<Float>(4), spans.spans[0].exit.distance, static_cast<Float>(1e-5), L"its exit",
                       LINE_INFO());

      // level through the walls at the belly: in and out of each wall
      SpanList walls;
      lathe.findSpans(rayCast(at(-2, 0, 0), OneX<Float4>()), walls);
      Assert::AreEqual(static_cast<ASizeT>(2), walls.count, L"two walls", LINE_INFO());
      const Float expected[] = {static_cast<Float>(1.2), static_cast<Float>(1.3), static_cast<Float>(2.7),
                                static_cast<Float>(2.8)};
      for (auto index = Zero<ASizeT>(); index < 2; ++index) {
        Assert::AreEqual(expected[2 * index], walls.spans[index].entry.distance, static_cast<Float>(1e-5), L"entry",
                         LINE_INFO());
        Assert::AreEqual(expected[2 * index + 1], walls.spans[index].exit.distance, static_cast<Float>(1e-5), L"exit",
                         LINE_INFO());
      }

      // from inside the wall, outwards: the ray starts in a span
      SpanList inWall;
      lathe.findSpans(rayCast(at(0.75, 0, 0), OneX<Float4>()), inWall);
      Assert::AreEqual(One<ASizeT>(), inWall.count, L"one span", LINE_INFO());
      Assert::IsTrue(inWall.spans[0].entry.distance < Zero<Float>(), L"begins behind", LINE_INFO());
    }

    TEST_METHOD(texCoordsRunAlongTheProfile) {
      // a cylinder: the bottom cap (length 1), the side (2) and the top cap (1)
      const Lathe cylinder(points({{1, -1}, {1, 1}}));
      Assert::AreEqual(static_cast<Float>(4), cylinder.getProfileLength(), L"its length", LINE_INFO());
      const auto side = nearestHit(cylinder, rayCast(at(0, 0, 3), -OneZ<Float4>()));
      Assert::AreEqual(Half<Float>(), y(side.texCoords), static_cast<Float>(1e-6), L"the side's middle", LINE_INFO());
      const auto top = nearestHit(cylinder, rayCast(at(0.5, 3, 0), -OneY<Float4>()));
      Assert::AreEqual(static_cast<Float>(0.875), y(top.texCoords), static_cast<Float>(1e-6), L"the top", LINE_INFO());
      assertDirection(OneY<Float4>(), top.surfaceNormal, L"the top's normal");
      const auto bottom = nearestHit(cylinder, rayCast(at(0.5, -3, 0), OneY<Float4>()));
      Assert::AreEqual(static_cast<Float>(0.125), y(bottom.texCoords), static_cast<Float>(1e-6), L"the bottom",
                       LINE_INFO());
      assertDirection(-OneY<Float4>(), bottom.surfaceNormal, L"the bottom's normal");
    }

    TEST_METHOD(smoothsNormalsWhereTheProfileTurnsGently) {
      // up a side, then slightly inwards (by 5.7 degrees) and to the axis at a flat dome
      const Profile profile{{0, -1}, {1, -1}, {1, 0}, {0.9, 1}, {0, 1.09}};
      const auto smoothing = Pi<Float>() / static_cast<Float>(6);
      const Lathe smooth(points(profile), smoothing);
      const Lathe faceted(points(profile));

      // halfway up the side: the normal bends half the way to the joint's, half of 5.7 degrees
      const auto sideRay = rayCast(at(3, -0.5, 0), -OneX<Float4>());
      const auto bent = nearestHit(smooth, sideRay);
      assertDirection(OneX<Float4>(), bent.surfaceNormal, L"the side's surface normal");
      const auto expectedTilt = std::atan(0.1) / 4;
      Assert::AreEqual(static_cast<Float>(std::sin(expectedTilt)), y(bent.smoothedNormal), static_cast<Float>(1e-4),
                       L"bent upwards", LINE_INFO());
      assertDirection(OneX<Float4>(), nearestHit(faceted, sideRay).smoothedNormal, L"not smoothed");

      // the dome's last segment towards the axis, where the normal turns up the axis
      const auto apex = nearestHit(smooth, rayCast(at(0.01, 3, 0), -OneY<Float4>()));
      Assert::IsTrue(y(apex.smoothedNormal) > static_cast<Float>(0.9999), L"along the axis at the apex", LINE_INFO());

      // the bottom's corner is too sharp
      const auto corner = nearestHit(smooth, rayCast(at(0.999, -3, 0), OneY<Float4>()));
      assertDirection(-OneY<Float4>(), corner.smoothedNormal, L"sharp at the bottom");
    }

    TEST_METHOD(startsOnItself) {
      const Lathe lathe(points(vase()));
      // into the wall from where a ray hit its outside (radius 0.65 at the height 0.3, inside 0.575), and away from it
      const auto hit = nearestHit(lathe, rayCast(at(-2, 0.3, 0), OneX<Float4>()));
      const auto inwards = rayCastFromHit(hit, OneX<Float4>());
      Assert::AreEqual(static_cast<Float>(0.075), nearestDistance(lathe, inwards), static_cast<Float>(1e-5),
                       L"through the wall", LINE_INFO());
      const auto outwards = rayCastFromHit(hit, -OneX<Float4>());
      Assert::AreEqual(static_cast<Float>(100), nearestDistance(lathe, outwards), L"away from it", LINE_INFO());
    }

    TEST_METHOD(smoothPointsLieOnTheSphereItStandsFor) {
      Profile circle;
      for (auto index = 0; index <= 16; ++index) {
        const auto angle = Pi<double>() * index / 16;
        circle.push_back({std::sin(angle), -std::cos(angle)});
      }
      const Lathe smooth(points(circle), static_cast<Float>(0.5));
      const Lathe flat(points(circle));
      for (auto index = 0; index < 200; ++index) {
        // (not at the poles, where the profile ends: the last cones' tips aren't smoothed)
        const auto height = 0.97 * (1 - (2 * index + 1) / 200.0);
        const auto across = std::sqrt(1 - height * height);
        const auto direction = at(across * std::cos(index * 2.4), height, across * std::sin(index * 2.4));
        const auto cast = rayCast(oneW(direction * Two<Float4>()), -zeroW(direction));
        const auto hit = nearestHit(smooth, cast);
        SmoothPoint point;
        const auto depth = One<Float>() - length3(hit.msVertex);
        if (smooth.smoothPointAt(hit, point)) {
          Assert::AreEqual(One<Float>(), length3(point.msVertex), static_cast<Float>(5e-5), L"on it", LINE_INFO());
          Assert::AreEqual(One<Float>(), dot3(point.normal, normalize3(zeroW(point.msVertex))),
                           static_cast<Float>(1e-4), L"its normal", LINE_INFO());
        } else {
          Assert::IsTrue(depth < static_cast<Float>(1e-4), L"none only at the corners", LINE_INFO());
        }
        Assert::IsFalse(flat.smoothPointAt(nearestHit(flat, cast), point), L"not without smoothing", LINE_INFO());
      }
    }

    TEST_METHOD(encloseNothingWithoutArea) {
      const Lathe point(points({{0.5, 0}}));
      Assert::AreEqual(Zero<ASizeT>(), point.getFaceCount(), L"one point", LINE_INFO());
      Assert::AreEqual(static_cast<Float>(100), nearestDistance(point, rayCast(at(-2, 0, 0), OneX<Float4>())),
                       L"one point", LINE_INFO());
      const Lathe axis(points({{0, -1}, {0, 1}}));
      Assert::AreEqual(static_cast<Float>(100), nearestDistance(axis, rayCast(at(0, 3, 0), -OneY<Float4>())),
                       L"along the axis", LINE_INFO());
      // their bounds are a point there, not the empty box, whose infinite ends a scene's tree can't sort
      for (const auto *const lathe : {&point, &axis}) {
        const auto bounding = lathe->getBounding();
        Assert::IsTrue(allTrue(bounding.minimum == bounding.maximum), L"a point", LINE_INFO());
        Assert::IsTrue(std::abs(y(bounding.minimum)) <= One<Float>(), L"on the profile", LINE_INFO());
      }
    }
  };
}
