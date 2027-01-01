#include "geometry_ray_checks.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <string>
#include <vector>

namespace primitives::test {
  RayCast rayCast(const Float4 &origin, const Float4 &direction, const Int orientation) {
    const auto culling = orientation == 0 ? Zero<Float4::VectorBoolType>() : cullingOrientationToMask(orientation);
    return RayCast{Ray{origin, direction}, culling, Size2(0, 0), static_cast<Float>(100)};
  }

  RayCast rayCastFrom(const Float4 &point, const Float4 &direction, const Int orientation) {
    const auto culling = orientation == 0 ? Zero<Float4::VectorBoolType>() : cullingOrientationToMask(orientation);
    return RayCast{Ray{point, direction}, culling, Size2(0, OwnId), static_cast<Float>(100)};
  }

  Float4 at(const double x, const double y, const double z) {
    return Float4(static_cast<Float>(x), static_cast<Float>(y), static_cast<Float>(z), One<Float>());
  }

  void assertSameSpanBothWays(
      const GeometryProbe::Span &spanOf, const Float4 &origin, const Float4 &direction, const wchar_t *message
  ) {
    const auto forth = spanOf(Ray(origin, direction));
    const auto back = spanOf(Ray(origin, Zero<Float4>() - direction));
    const auto tolerance = static_cast<Float>(1e-4);
    Assert::AreEqual(x(forth) <= y(forth), x(back) <= y(back), message);
    if (x(forth) <= y(forth)) {
      Assert::AreEqual(x(forth), -y(back), tolerance, message);
      Assert::AreEqual(y(forth), -x(back), tolerance, message);
    }
  }

  void assertDistance(const Float expected, const Float actual, const wchar_t *message) {
    Assert::AreEqual(
        expected, actual, static_cast<Float>(16) * std::numeric_limits<Float>::epsilon(), message, LINE_INFO()
    );
  }

  void assertUnitGradient(const GeometryProbe::Distance &distance, const Float4 &point, const wchar_t *message) {
    Assert::AreEqual(
        One<Float>(), length3(gradientAt(distance, point)),
        static_cast<Float>(4) * std::sqrt(std::numeric_limits<Float>::epsilon()), message, LINE_INFO()
    );
  }

  namespace {
    // How far apart the points of a difference are, for it to keep half of the distances' digits: 1e-3 in single
    // precision, where a tube of the radius 0.02 still bends the gradient by 1e-3 only
    Float gradientOffset() {
      return static_cast<Float>(3) * std::sqrt(std::numeric_limits<Float>::epsilon());
    }

    // Whether the distance's slopes before and behind the point differ along an axis, as a smooth surface's bound's
    // don't: where the bound changes from one function to another next to the point
    bool creasedAt(const GeometryProbe::Distance &distance, const Float4 &point) {
      const auto offset = gradientOffset();
      const auto here = distance(point);
      for (const auto &axis : {OneX<Float4>(), OneY<Float4>(), OneZ<Float4>()}) {
        const auto step = Float4(offset) * axis;
        const auto bend = (distance(point + step) + distance(point - step) - Two<Float>() * here) / offset;
        if (std::abs(bend) > static_cast<Float>(0.05)) {
          return true;
        }
      }
      return false;
    }
  }

  Float4 gradientAt(const GeometryProbe::Distance &distance, const Float4 &point) {
    const auto offset = gradientOffset();
    const auto along = [&](const Float4 &axis) {
      const auto step = Float4(offset) * axis;
      return (distance(point + step) - distance(point - step)) / (Two<Float>() * offset);
    };
    return Float4(along(OneX<Float4>()), along(OneY<Float4>()), along(OneZ<Float4>()), Zero<Float>());
  }

  namespace {
    using Distance = GeometryProbe::Distance;

    // How far the squared length of an exact distance's gradient is off 1 by the distance's rounding, at most; farther
    // off at edges
    const auto UnitTolerance = std::max(1e-4, 16384.0 * static_cast<double>(std::numeric_limits<Float>::epsilon()));

    // A ray in double precision, its direction of length 1
    struct ReferenceRay {
      double origin[3];
      double direction[3];
      double length;

      explicit ReferenceRay(const Ray &ray) {
        length = std::sqrt(
            static_cast<double>(ray.direction[0]) * ray.direction[0]
            + static_cast<double>(ray.direction[1]) * ray.direction[1]
            + static_cast<double>(ray.direction[2]) * ray.direction[2]
        );
        for (auto axis = 0; axis < 3; ++axis) {
          origin[axis] = ray.origin[axis];
          direction[axis] = ray.direction[axis] / length;
        }
      }

      [[nodiscard]] Float4 pointAt(const double t) const {
        return Float4(
            static_cast<Float>(origin[0] + t * direction[0]), static_cast<Float>(origin[1] + t * direction[1]),
            static_cast<Float>(origin[2] + t * direction[2]), One<Float>()
        );
      }

      [[nodiscard]] double distanceAt(const Distance &distance, const double t) const {
        return static_cast<double>(distance(pointAt(t)));
      }
    };

    struct Crossing {
      double t;
      bool entry;
      // how deep the ray gets on the shallower side of it: what rounding may leave out
      double depth;
    };

    std::vector<Crossing> crossingsOf(const Distance &distance, const ReferenceRay &ray, const double from) {
      constexpr auto minStep = 1e-4;
      constexpr auto to = 8.0;
      std::vector<Crossing> crossings;
      std::vector<double> depths{0.0};
      auto t = from;
      auto here = ray.distanceAt(distance, t);
      while (t < to) {
        depths.back() = std::max(depths.back(), std::abs(here));
        const auto next = t + std::max(0.999 * std::abs(here), minStep);
        const auto there = ray.distanceAt(distance, next);
        if ((here < 0.0) != (there < 0.0)) {
          auto before = t;
          auto after = next;
          for (auto step = 0; step < 40; ++step) {
            const auto middle = 0.5 * (before + after);
            ((ray.distanceAt(distance, middle) < 0.0) == (here < 0.0) ? before : after) = middle;
          }
          crossings.push_back({0.5 * (before + after), there < 0.0, 0.0});
          depths.push_back(0.0);
        }
        t = next;
        here = there;
      }
      for (auto index = ASizeT{0}; index < crossings.size(); ++index) {
        crossings[index].depth = std::min(depths[index], depths[index + 1]);
      }
      return crossings;
    }

    std::wstring describe(const Ray &ray, const Int culling, const wchar_t *what) {
      std::wstring message(what);
      for (const auto &vector : {ray.origin, ray.direction}) {
        message += L" (" + std::to_wstring(vector[0]) + L", " + std::to_wstring(vector[1]) + L", "
            + std::to_wstring(vector[2]) + L")";
      }
      return message + L" culling " + std::to_wstring(culling);
    }

    std::wstring describe(const RayCast &rayCast, const wchar_t *what) {
      return describe(rayCast.ray, cullingOrientation(rayCast), what);
    }

    // Compares the geometry's nearest intersection with the first crossing from the given one on that the ray sees
    void assertHitsFirst(
        const GeometryProbe &probe, const RayCast &rayCast, const std::vector<Crossing> &crossings, const ASizeT first
    ) {
      if (probe.entryBehindStart && !frontfaceCulled(rayCast)
          && probe.distance(rayCast.ray.origin) < static_cast<Float>(-1e-4)) {
        return;
      }
      const ReferenceRay ray(rayCast.ray);
      const auto seen = [&](const Crossing &crossing) {
        return !(crossing.entry ? frontfaceCulled(rayCast) : backfaceCulled(rayCast));
      };
      const auto expected = std::find_if(crossings.begin() + first, crossings.end(), seen);
      const auto hit = probe.nearest(rayCast, OwnId);
      const auto t = hit.distance;
      const auto hits = t < rayCast.maxDistance;
      if (expected == crossings.end()) {
        // a hit only where the ray grazes the geometry
        Assert::IsTrue(
            !hits || std::abs(ray.distanceAt(probe.distance, t * ray.length)) < 1e-5,
            describe(rayCast, L"expected no hit").c_str(), LINE_INFO()
        );
        return;
      }
      if (expected->depth < 1e-3) {
        return;
      }
      Assert::IsTrue(hits, describe(rayCast, L"expected a hit").c_str(), LINE_INFO());
      Assert::AreEqual(expected->t, t * ray.length, 2e-3, describe(rayCast, L"distance").c_str(), LINE_INFO());
      Assert::AreEqual(
          0.0, ray.distanceAt(probe.distance, t * ray.length), 2e-5, describe(rayCast, L"on the surface").c_str(),
          LINE_INFO()
      );
      if (probe.gradient == GeometryProbe::Gradient::None) {
        return;
      }
      Assert::AreEqual(
          One<Float>(), length3(hit.normal), static_cast<Float>(1e-5), describe(rayCast, L"unit normal").c_str(),
          LINE_INFO()
      );

      // the normal, except at edges, where the distance has no gradient: an exact one's isn't 1 long there, a bound's
      // differs before and behind the point
      const auto hitPoint = point(rayCast.ray, t);
      const auto gradient = gradientAt(probe.distance, hitPoint);
      const auto steepness = static_cast<double>(length3(gradient));
      const auto unit = probe.gradient == GeometryProbe::Gradient::Unit;
      if (unit ? std::abs(steepness * steepness - 1.0) >= UnitTolerance
               : steepness < 0.1 || creasedAt(probe.distance, hitPoint)) {
        return;
      }
      for (auto axis = 0; axis < 3; ++axis) {
        Assert::AreEqual(
            static_cast<double>(gradient[axis]) / (unit ? 1.0 : steepness), static_cast<double>(hit.normal[axis]),
            5e-3, describe(rayCast, L"outward normal").c_str(), LINE_INFO()
        );
      }
    }

    // Compares a convex solid's span with the crossings of the ray's line, also those behind its start
    void assertSpansTheCrossings(const GeometryProbe &probe, const Ray &ray) {
      const ReferenceRay reference(ray);
      const auto crossings = crossingsOf(probe.distance, reference, -4.0);
      const auto span = probe.span(ray);
      const auto entry = static_cast<double>(x(span)) * reference.length;
      const auto exit = static_cast<double>(y(span)) * reference.length;
      if (crossings.empty()) {
        // a span only where the line grazes the solid
        Assert::IsTrue(
            !(entry <= exit) || reference.distanceAt(probe.distance, 0.5 * (entry + exit)) > -1e-4,
            describe(ray, 0, L"expected no span").c_str(), LINE_INFO()
        );
        return;
      }
      // not where it grazes the solid, and not where the solid lies behind the start: a test may leave that out
      if (crossings.size() != 2 || !crossings[0].entry || crossings[1].entry || crossings[0].depth < 1e-3
          || crossings[1].depth < 1e-3 || crossings[1].t < 0.0) {
        return;
      }
      Assert::AreEqual(crossings[0].t, entry, 2e-3, describe(ray, 0, L"the span's entry").c_str(), LINE_INFO());
      Assert::AreEqual(crossings[1].t, exit, 2e-3, describe(ray, 0, L"the span's exit").c_str(), LINE_INFO());
    }

    // A point of the cube from -1 to 1 by the index, evenly spread (the multiples of irrational numbers)
    Float4 spreadPoint(const ASizeT index, const double offset) {
      const auto coordinate = [&](const double step) {
        const auto value = offset + step * static_cast<double>(index + 1);
        return static_cast<Float>(2.0 * (value - std::floor(value)) - 1.0);
      };
      return Float4(coordinate(0.8191725134), coordinate(0.6710436067), coordinate(0.5497004779), Zero<Float>());
    }
  }

  void assertNeverSteeperThanOne(const GeometryProbe &probe) {
    const auto halfExtents = halfLengths(probe.bounds);
    const auto middle = center(probe.bounds, halfExtents);
    const auto around = halfExtents + Half<Float4>();
    for (auto index = ASizeT{0}; index < 2000; ++index) {
      // any two points, and two near each other
      const auto from = oneW(middle + around * spreadPoint(index, 0.37));
      const auto to = index % 2 == 0 ? oneW(middle + around * spreadPoint(index, 0.83))
                                     : from + Float4(static_cast<Float>(0.05)) * spreadPoint(index, 0.83);
      const auto apart = length3(to - from);
      const auto rounding = static_cast<Float>(64) * std::numeric_limits<Float>::epsilon();
      Assert::IsTrue(
          std::abs(probe.distance(to) - probe.distance(from))
              <= apart * (One<Float>() + static_cast<Float>(1e-4)) + rounding,
          describe(Ray{from, to - from}, 0, L"steeper than 1 between").c_str(), LINE_INFO()
      );
    }
  }

  void assertMatchesSignedDistance(const GeometryProbe &probe) {
    assertNeverSteeperThanOne(probe);
    const auto halfExtents = halfLengths(probe.bounds);
    const auto middle = center(probe.bounds, halfExtents);
    for (auto index = ASizeT{0}; index < 400; ++index) {
      const auto target = oneW(middle + halfExtents * spreadPoint(index, 0.5));
      const auto aside = spreadPoint(index, 0.17);
      const auto radius = index % 4 == 0 ? static_cast<Float>(0.6) : static_cast<Float>(4);
      const auto origin = oneW(middle + Float4(radius) * normalize3(aside));
      const auto scale = index % 3 == 0   ? One<Float>()
                         : index % 3 == 1 ? static_cast<Float>(0.25)
                                          : static_cast<Float>(4);
      const auto direction = Float4(scale) * normalize3(zeroW(target - origin));
      if (std::abs(probe.distance(origin)) < static_cast<Float>(1e-3)) {
        continue;
      }
      const Ray ray{origin, direction};
      const auto crossings = crossingsOf(probe.distance, ReferenceRay(ray), 0.0);
      for (const auto orientation : {-1, 0, 1}) {
        assertHitsFirst(probe, rayCast(origin, direction, orientation), crossings, 0);
      }
      if (probe.span) {
        assertSpansTheCrossings(probe, ray);
      }

      // from the hit on, into the geometry or away from it
      const auto first = rayCast(origin, direction);
      const auto hit = probe.nearest(first, OwnId);
      if (!(hit.distance < first.maxDistance)) {
        continue;
      }
      const auto surfacePoint = point(first.ray, hit.distance);
      const auto gradient = gradientAt(probe.distance, surfacePoint);
      if (length3(gradient) < static_cast<Float>(0.1)) {
        continue;
      }
      const auto onwards = Float4(scale) * normalize3(spreadPoint(index, 0.71));
      const auto leaving = dot3(onwards, normalize3(gradient));
      if (std::abs(leaving) < static_cast<Float>(0.05) * scale) {
        continue;
      }
      const auto fromSurface = crossingsOf(probe.distance, ReferenceRay(Ray{surfacePoint, onwards}), -0.01);
      const auto own = std::ranges::find_if(fromSurface, [&](const Crossing &crossing) {
        return crossing.entry == (leaving < Zero<Float>()) && std::abs(crossing.t) < 2e-4;
      });
      if (own == fromSurface.end()) {
        continue;
      }
      for (const auto orientation : {-1, 0, 1}) {
        assertHitsFirst(
            probe, rayCastFrom(surfacePoint, onwards, orientation), fromSurface,
            static_cast<ASizeT>(own - fromSurface.begin()) + 1
        );
      }
    }
  }
}
