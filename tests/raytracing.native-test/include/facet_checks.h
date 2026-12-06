#pragma once

#include "raytracing_tests.h"

#include <raytracing/geometry/forms/Form.h>
#include <raytracing/geometry/forms/SpanList.h>

#include <algorithm>
#include <vector>

namespace raytracer::test {
  // What the facets that stand for a solid's surface are checked by

  [[nodiscard]] inline double areaOf(const std::vector<Facet> &facets) {
    auto area = 0.0;
    for (const auto &facet : facets) {
      area += 0.5 * static_cast<double>(length3(cross3(zeroW(facet.v1 - facet.v0), zeroW(facet.v2 - facet.v0))));
    }
    return area;
  }

  // Signed by the facets' windings (Gauss)
  [[nodiscard]] inline double volumeOf(const std::vector<Facet> &facets) {
    auto volume = 0.0;
    for (const auto &facet : facets) {
      volume += static_cast<double>(dot3(facet.v0, cross3(facet.v1, facet.v2))) / 6.0;
    }
    return volume;
  }

  [[nodiscard]] inline RayCast lineFrom(const Float4 &origin, const Float4 &direction) {
    return RayCast(
        Ray(oneW(origin), zeroW(direction)), cullingOrientationToMask(Zero<Int>()), Zero<Size2>(), Infinity<Float>()
    );
  }

  // The solid's volume by the spans of lines along x through its box
  [[nodiscard]] inline double tracedVolume(const Form &form) {
    constexpr int Steps = 160;
    const auto box = form.getBounding();
    const auto sizes = extents(box);
    const auto cell = static_cast<double>(y(sizes)) * static_cast<double>(z(sizes)) / (Steps * Steps);
    auto volume = 0.0;
    for (auto row = 0; row < Steps; ++row) {
      for (auto column = 0; column < Steps; ++column) {
        const auto origin = box.minimum + sizes
            * Float4(
                NegativeOne<Float>(), (static_cast<Float>(row) + Half<Float>()) / static_cast<Float>(Steps),
                (static_cast<Float>(column) + Half<Float>()) / static_cast<Float>(Steps), Zero<Float>()
            );
        SpanList spans;
        form.findSpans(lineFrom(origin, OneX<Float4>()), spans);
        for (const auto &span : spans) {
          volume += static_cast<double>(span.exit.distance - span.entry.distance) * cell;
        }
      }
    }
    return volume;
  }

  // By the spans of three lines through the point: most of them tell (a line may graze the solid)
  [[nodiscard]] inline bool isInside(const Form &form, const Float4 &point) {
    auto inside = 0;
    for (const auto &direction :
         {Float4(static_cast<Float>(0.3713), static_cast<Float>(0.7428), static_cast<Float>(0.5571), 0),
          Float4(static_cast<Float>(-0.8018), static_cast<Float>(0.2673), static_cast<Float>(0.5345), 0),
          Float4(static_cast<Float>(0.1826), static_cast<Float>(-0.3651), static_cast<Float>(-0.9129), 0)}) {
      SpanList spans;
      form.findSpans(lineFrom(point, direction), spans);
      inside += static_cast<int>(!spans.empty() && !(spans.begin()->entry.distance > Zero<Float>()));
    }
    return inside >= 2;
  }

  // How many of the facets don't lie on the solid's surface, facing out of it: just above a point near each corner is
  // outside, just below it inside
  [[nodiscard]] inline ASizeT facetsOffTheSurface(const Form &form, const std::vector<Facet> &facets, Float offset) {
    auto off = Zero<ASizeT>();
    for (const auto &facet : facets) {
      const auto normal = normalize3(cross3(zeroW(facet.v1 - facet.v0), zeroW(facet.v2 - facet.v0)));
      const auto middle = (facet.v0 + facet.v1 + facet.v2) / Float4(static_cast<Float>(3));
      auto wrong = false;
      for (const auto &corner : {facet.v0, facet.v1, facet.v2}) {
        const auto point = mix(corner, middle, static_cast<Float>(0.05));
        wrong = wrong || isInside(form, point + normal * Float4(offset)) ||
                !isInside(form, point - normal * Float4(offset));
      }
      off += static_cast<ASizeT>(wrong);
    }
    return off;
  }
}
