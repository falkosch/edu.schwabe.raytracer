#include "primitives_tests.h"

#include "geometry_ray_checks.h"

#include <cmath>

namespace primitives::test {
  TEST_CLASS(DiscGeometryTest) {
    static GeometryProbe::Distance distance() {
      return [](const Float4 &point) { return signedDistance(DiscGeometry(), point); };
    }

    // A coordinate from -1 to 1 by the index, evenly spread (the multiples of an irrational number)
    static double spread(const ASizeT index, const double step, const double offset) {
      const auto value = offset + step * static_cast<double>(index + 1);
      return 2.0 * (value - std::floor(value)) - 1.0;
    }

  public:
    TEST_METHOD(signedDistanceIsNeverNegative) {
      const DiscGeometry disc;
      assertDistance(Zero<Float>(), signedDistance(disc, at(0, 0, 0)), L"the center");
      assertDistance(Zero<Float>(), signedDistance(disc, at(0.6, 0, -0.8)), L"the rim");
      assertDistance(static_cast<Float>(0.25), signedDistance(disc, at(0.5, 0.25, 0.3)), L"above it");
      assertDistance(static_cast<Float>(0.25), signedDistance(disc, at(0.5, -0.25, 0.3)), L"below it");
      assertDistance(static_cast<Float>(4), signedDistance(disc, at(-3, 0, 4)), L"beside it");
      assertDistance(static_cast<Float>(5), signedDistance(disc, at(0, -4, 4)), L"beyond the rim");
    }

    TEST_METHOD(signedDistanceIsExact) {
      assertUnitGradient(distance(), at(0.3, 0.5, 0.2), L"above it");
      assertUnitGradient(distance(), at(2, -0.5, 1), L"beyond the rim");
      assertNeverSteeperThanOne({bounding(DiscGeometry()), distance(), {}, {}});
    }

    // The disc has no inside, so its distance along a ray doesn't change its sign. But the disc is convex, and so is
    // the distance from it along a ray, whose lowest point a search by thirds finds: the ray hits the disc there if
    // the distance is 0 there.
    TEST_METHOD(hitsWhereItsDistanceIsZero) {
      const DiscGeometry disc;
      for (auto index = ASizeT{0}; index < 400; ++index) {
        // through the square from -1.5 to 1.5 in the disc's plane, from 4 or 0.6 away, by directions of three lengths
        const auto target = at(1.5 * spread(index, 0.8191725134, 0.5), 0.0, 1.5 * spread(index, 0.5497004779, 0.5));
        const auto aside = at(
            spread(index, 0.8191725134, 0.17), spread(index, 0.6710436067, 0.17), spread(index, 0.5497004779, 0.17)
        );
        const auto radius = index % 4 == 0 ? static_cast<Float>(0.6) : static_cast<Float>(4);
        const auto origin = oneW(Float4(radius) * normalize3(zeroW(aside)));
        const auto scale = index % 3 == 0   ? One<Float>()
                           : index % 3 == 1 ? static_cast<Float>(0.25)
                                            : static_cast<Float>(4);
        const auto direction = Float4(scale) * normalize3(zeroW(target - origin));
        // not next to the disc's plane or nearly along it
        const auto least = static_cast<Float>(0.01);
        if (std::abs(y(origin)) < least || std::abs(y(direction)) < least * scale) {
          continue;
        }
        const Ray ray{origin, direction};
        const auto along = [&](const double t) {
          return static_cast<double>(signedDistance(disc, point(ray, static_cast<Float>(t))));
        };
        auto from = 0.0;
        auto to = 8.0 / static_cast<double>(scale);
        for (auto step = 0; step < 100; ++step) {
          const auto first = from + (to - from) / 3.0;
          const auto second = to - (to - from) / 3.0;
          if (along(first) < along(second)) {
            to = second;
          } else {
            from = first;
          }
        }
        const auto nearest = 0.5 * (from + to);
        const auto lowest = along(nearest);
        // not where it grazes the rim or starts next to the disc
        if ((lowest > 1e-5 && lowest < 1e-3) || nearest < 1e-3) {
          continue;
        }
        for (const auto orientation : {-1, 0, 1}) {
          const auto cast = rayCast(origin, direction, orientation);
          const auto t = nearestIntersection(cast, disc, OwnId);
          if (lowest > 1e-5) {
            Assert::AreEqual(cast.maxDistance, t, L"past the rim", LINE_INFO());
            continue;
          }
          Assert::IsTrue(t < cast.maxDistance, L"through the disc", LINE_INFO());
          Assert::AreEqual(nearest, static_cast<double>(t), 2e-3, L"where it is nearest", LINE_INFO());
          Assert::AreEqual(
              Zero<Float>(), signedDistance(disc, point(ray, t)), static_cast<Float>(1e-5), L"on it", LINE_INFO()
          );
          // the side it comes from, or where front faces are culled the side it leaves through
          const auto facing = dot3(normalAt(disc, cast), direction) < Zero<Float>();
          Assert::AreEqual(orientation != 1, facing, L"the face", LINE_INFO());
        }
        if (lowest <= 1e-5) {
          // from the disc on, it doesn't meet it again
          const auto onwards = rayCastFrom(point(ray, static_cast<Float>(nearest)), direction);
          Assert::AreEqual(
              onwards.maxDistance, nearestIntersection(onwards, disc, OwnId), L"from the disc", LINE_INFO()
          );
        }
      }
    }
  };
}
