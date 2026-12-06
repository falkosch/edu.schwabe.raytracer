#include "form_ray_checks.h"

#include <raytracing/geometry/forms/meshes/MeshGeometryNode.h>

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

namespace raytracer::test {
  RayCast rayCast(const Float4 &origin, const Float4 &direction, const Float maxDistance) {
    return RayCast{Ray{origin, direction}, Zero<Float4::VectorBoolType>(), Size2(0, 0), maxDistance};
  }

  RayCast culledRayCast(const Float4 &origin, const Float4 &direction, const Int orientation) {
    return RayCast{Ray{origin, direction}, cullingOrientationToMask(orientation), Size2(0, 0), static_cast<Float>(100)};
  }

  RayCast rayCastFrom(const Form &form, const Float4 &point, const Float4 &direction, const Int orientation) {
    const auto culling =
        orientation == 0 ? Zero<Float4::VectorBoolType>() : cullingOrientationToMask(orientation);
    return RayCast{Ray{point, direction}, culling, Size2(0, reinterpret_cast<ASizeT>(&form)), static_cast<Float>(100)};
  }

  RayCast rayCastFromHit(const FacetIntersection &hit, const Float4 &direction, const Int orientation) {
    const auto culling =
        orientation == 0 ? Zero<Float4::VectorBoolType>() : cullingOrientationToMask(orientation);
    return RayCast{
        Ray{hit.msVertex, direction}, culling, Size2(0, reinterpret_cast<ASizeT>(hit.node)), static_cast<Float>(100)
    };
  }

  Float firstSeenSpanBound(const Form &form, const RayCast &rayCast) {
    SpanList spans;
    form.findSpans(rayCast, spans);
    Assert::IsTrue(spans.knownUntil == Infinity<Float>(), L"all spans fit", LINE_INFO());
    auto previous = NegativeInfinity<Float>();
    for (const auto &span : spans) {
      Assert::IsTrue(span.entry.distance <= span.exit.distance, L"a span's entry before its exit", LINE_INFO());
      Assert::IsTrue(
          spans.begin() == &span || previous < span.entry.distance, L"spans in order and apart", LINE_INFO()
      );
      Assert::IsTrue(span.exit.distance > Zero<Float>(), L"spans that end ahead", LINE_INFO());
      previous = span.exit.distance;
    }
    for (const auto &span : spans) {
      if (!frontfaceCulled(rayCast) && span.entry.distance >= Zero<Float>()) {
        return min(span.entry.distance, rayCast.maxDistance);
      }
      if (!backfaceCulled(rayCast) && span.exit.distance > Zero<Float>()) {
        return min(span.exit.distance, rayCast.maxDistance);
      }
    }
    return rayCast.maxDistance;
  }

  Float nearestDistance(const Form &form, const RayCast &rayCast) {
    FacetIntersection hit{};
    return form.findNearestIntersection(rayCast, nullptr, hit);
  }

  FacetIntersection nearestHit(const Form &form, const RayCast &rayCast) {
    FacetIntersection hit{};
    const auto distance = form.findNearestIntersection(rayCast, nullptr, hit);
    Assert::IsTrue(distance < rayCast.maxDistance, L"the ray hits the form", LINE_INFO());
    return hit;
  }

  void assertDirection(const Float4 &expected, const Float4 &actual, const wchar_t *message) {
    Assert::AreEqual(Zero<Float>(), length3(expected - actual), static_cast<Float>(1e-5), message, LINE_INFO());
  }

  namespace {
    using Distance = std::function<double(double, double, double)>;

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

      [[nodiscard]] double distanceAt(const Distance &distance, const double t) const {
        return distance(origin[0] + t * direction[0], origin[1] + t * direction[1], origin[2] + t * direction[2]);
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

    std::wstring describe(const RayCast &rayCast, const wchar_t *what) {
      const auto &ray = rayCast.ray;
      std::wstring message(what);
      for (const auto &vector : {ray.origin, ray.direction}) {
        message += L" (" + std::to_wstring(vector[0]) + L", " + std::to_wstring(vector[1]) + L", "
            + std::to_wstring(vector[2]) + L")";
      }
      return message + L" culling " + std::to_wstring(cullingOrientation(rayCast));
    }

    // Compares the form's nearest intersection with the first crossing from the given one on that the ray sees
    void assertHitsFirst(
        const Form &form, const Distance &distance, const RayCast &rayCast, const std::vector<Crossing> &crossings,
        const ASizeT first
    ) {
      const ReferenceRay ray(rayCast.ray);
      const auto seen = [&](const Crossing &crossing) {
        return !(crossing.entry ? frontfaceCulled(rayCast) : backfaceCulled(rayCast));
      };
      const auto expected = std::find_if(crossings.begin() + first, crossings.end(), seen);
      FacetIntersection hit{};
      const auto t = form.findNearestIntersection(rayCast, nullptr, hit);
      const auto hits = t < rayCast.maxDistance;
      if (form.isSolid()) {
        Assert::AreEqual(t, firstSeenSpanBound(form, rayCast), describe(rayCast, L"spans").c_str(), LINE_INFO());
      }
      if (expected == crossings.end()) {
        // a hit only where the ray grazes the form
        Assert::IsTrue(
            !hits || std::abs(ray.distanceAt(distance, t * ray.length)) < 1e-5,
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
          0.0, ray.distanceAt(distance, t * ray.length), 2e-5, describe(rayCast, L"on the surface").c_str(),
          LINE_INFO()
      );
      Assert::AreEqual(
          One<Float>(), length3(hit.surfaceNormal), static_cast<Float>(1e-5), describe(rayCast, L"unit normal").c_str(),
          LINE_INFO()
      );

      // the normal, except at edges, where the distance has no gradient
      constexpr auto offset = 1e-5;
      double gradient[3];
      auto squaredLength = 0.0;
      for (auto axis = 0; axis < 3; ++axis) {
        double ahead[3];
        double behind[3];
        for (auto other = 0; other < 3; ++other) {
          ahead[other] = behind[other] = ray.origin[other] + t * ray.length * ray.direction[other];
        }
        ahead[axis] += offset;
        behind[axis] -= offset;
        gradient[axis] = (distance(ahead[0], ahead[1], ahead[2]) - distance(behind[0], behind[1], behind[2]))
            / (2.0 * offset);
        squaredLength += gradient[axis] * gradient[axis];
      }
      if (std::abs(squaredLength - 1.0) < 1e-4) {
        for (auto axis = 0; axis < 3; ++axis) {
          Assert::AreEqual(
              gradient[axis], static_cast<double>(hit.surfaceNormal[axis]), 5e-3,
              describe(rayCast, L"outward normal").c_str(), LINE_INFO()
          );
        }
      }
      // in [0, 1], but where a plane or a mesh tiles them (a CSG node's half-space, a mesh's planar mapping)
      for (auto axis = 0;
           axis < 2 && !dynamic_cast<const Plane *>(hit.node) && !dynamic_cast<const MeshGeometryNode *>(hit.node);
           ++axis) {
        Assert::IsTrue(
            hit.texCoords[axis] >= static_cast<Float>(-1e-5)
                && hit.texCoords[axis] <= One<Float>() + static_cast<Float>(1e-5),
            describe(rayCast, L"texture coordinates").c_str(), LINE_INFO()
        );
      }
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

  void assertMatchesSignedDistance(
      const Form &form, const std::function<double(double x, double y, double z)> &distance
  ) {
    const auto bounding = form.getBounding();
    const auto center = Half<Float4>() * (bounding.minimum + bounding.maximum);
    const auto halfExtents = Half<Float4>() * (bounding.maximum - bounding.minimum);
    for (auto index = ASizeT{0}; index < 400; ++index) {
      const auto target = oneW(center + halfExtents * spreadPoint(index, 0.5));
      const auto aside = spreadPoint(index, 0.17);
      const auto radius = index % 4 == 0 ? static_cast<Float>(0.6) : static_cast<Float>(4);
      const auto origin = oneW(radius * normalize3(aside));
      const auto scale = index % 3 == 0   ? One<Float>()
                         : index % 3 == 1 ? static_cast<Float>(0.25)
                                          : static_cast<Float>(4);
      const auto direction = scale * normalize3(zeroW(target - origin));
      if (std::abs(distance(origin[0], origin[1], origin[2])) < 1e-3) {
        continue;
      }
      const auto crossings = crossingsOf(distance, ReferenceRay(Ray{origin, direction}), 0.0);
      for (const auto orientation : {-1, 0, 1}) {
        const auto cast =
            orientation == 0 ? rayCast(origin, direction) : culledRayCast(origin, direction, orientation);
        assertHitsFirst(form, distance, cast, crossings, 0);
      }

      // from the hit on, into the form or away from it
      FacetIntersection hit{};
      const auto first = rayCast(origin, direction);
      if (!(form.findNearestIntersection(first, nullptr, hit) < first.maxDistance)) {
        continue;
      }
      const auto onwards = scale * normalize3(spreadPoint(index, 0.71));
      const auto leaving = dot3(onwards, hit.surfaceNormal);
      if (std::abs(leaving) < static_cast<Float>(0.05) * scale) {
        continue;
      }
      const auto fromSurface = crossingsOf(distance, ReferenceRay(Ray{hit.msVertex, onwards}), -0.01);
      const auto own = std::ranges::find_if(fromSurface, [&](const Crossing &crossing) {
        return crossing.entry == (leaving < Zero<Float>()) && std::abs(crossing.t) < 2e-4;
      });
      if (own == fromSurface.end()) {
        continue;
      }
      for (const auto orientation : {-1, 0, 1}) {
        assertHitsFirst(
            form, distance, rayCastFromHit(hit, onwards, orientation), fromSurface,
            static_cast<ASizeT>(own - fromSurface.begin()) + 1
        );
      }
    }
  }
}
