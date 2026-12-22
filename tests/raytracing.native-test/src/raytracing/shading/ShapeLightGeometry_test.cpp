#include "raytracing_tests.h"

#include <raytracing/shading/LightInfo.h>
#include <raytracing/shading/ShapeLightGeometry.h>
#include <raytracing/shading/SpotLightPatch.h>

#include <algorithm>
#include <cmath>
#include <limits>
#include <numbers>
#include <utility>
#include <vector>

namespace raytracer::test {
  TEST_CLASS(ShapeLightGeometryTest) {
    // A tube of radius 0.1 along x, 1 long, around (0, 2, 0)
    static LightInfo tubeLight(const Float radius = static_cast<Float>(0.1), const Float halfLength = Half<Float>()) {
      LightInfo light{};
      light.position = Float4(Zero<Float>(), Two<Float>(), Zero<Float>(), One<Float>());
      ShapeLightGeometry shape{};
      shape.kind = ShapeLightKind::Tube;
      shape.axis = OneX<Float4>();
      shape.tangentU = OneZ<Float4>();
      shape.tangentV = cross3(shape.axis, shape.tangentU);
      shape.radius = radius;
      shape.halfLength = halfLength;
      light.shape = shape;
      return light;
    }

    // A disc of radius 0.3 around (0, 2, 0) facing down
    static LightInfo discLight(const bool twoSided = false) {
      LightInfo light{};
      light.position = Float4(Zero<Float>(), Two<Float>(), Zero<Float>(), One<Float>());
      ShapeLightGeometry shape{};
      shape.radius = static_cast<Float>(0.3);
      shape.twoSided = twoSided;
      light.shape = shape;
      return light;
    }

    // A rectangle or an ellipse around (0, 2, 0) facing down, 0.4 each way along x and 0.15 along z
    static LightInfo flatLight(const ShapeLightKind kind, const bool twoSided = false) {
      LightInfo light{};
      light.position = Float4(Zero<Float>(), Two<Float>(), Zero<Float>(), One<Float>());
      ShapeLightGeometry shape{};
      shape.kind = kind;
      shape.axis = -OneY<Float4>();
      shape.tangentU = OneX<Float4>();
      shape.tangentV = cross3(shape.axis, shape.tangentU);
      shape.radius = static_cast<Float>(0.4);
      shape.halfLength = static_cast<Float>(0.15);
      shape.twoSided = twoSided;
      light.shape = shape;
      return light;
    }

    static void components(const Float4 &value, double (&out)[3]) {
      out[0] = static_cast<double>(x(value));
      out[1] = static_cast<double>(y(value));
      out[2] = static_cast<double>(z(value));
    }

    static double dot(const double (&a)[3], const double (&b)[3]) {
      return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
    }

    // The projected solid angle of the shape's surface seen from the point (normal n): its cells (the tube's side by
    // angle and length, its caps and the disc by radius and angle) whose surface faces the point and lies above its
    // horizon, the cosines per squared distance; a convex shape doesn't hide its own parts that face the point
    static double reference(const LightInfo &light, const Float4 &point, const Float4 &normal) {
      const auto &shape = *light.shape;
      double axis[3], tu[3], tv[3], n[3], center[3];
      components(shape.axis, axis);
      components(shape.tangentU, tu);
      components(shape.tangentV, tv);
      components(normal, n);
      components(light.position - point, center);
      const auto r = static_cast<double>(shape.radius);
      const auto h = static_cast<double>(shape.halfLength);
      auto sum = 0.0;
      const auto add = [&](const double (&at)[3], const double (&surface)[3], const double area, const bool twoSided) {
        const auto distanceSquared = dot(at, at);
        const auto distance = std::sqrt(distanceSquared);
        auto facing = -dot(at, surface) / distance;
        if (twoSided) {
          facing = std::abs(facing);
        }
        const auto cosine = dot(at, n) / distance;
        if (facing > 0.0 && cosine > 0.0) {
          sum += facing * cosine / distanceSquared * area;
        }
      };
      constexpr int Rings = 300;
      constexpr int Sectors = 600;
      const auto disc = [&](const double offset, const double sign, const bool twoSided) {
        for (int i = 0; i < Rings; ++i) {
          const auto inner = r * i / Rings;
          const auto outer = r * (i + 1) / Rings;
          const auto rr = 0.5 * (inner + outer);
          const auto area = std::numbers::pi * (outer * outer - inner * inner) / Sectors;
          for (int j = 0; j < Sectors; ++j) {
            const auto angle = 2.0 * std::numbers::pi * (j + 0.5) / Sectors;
            double at[3], surface[3];
            for (int k = 0; k < 3; ++k) {
              at[k] = center[k] + axis[k] * offset + rr * (std::cos(angle) * tu[k] + std::sin(angle) * tv[k]);
              surface[k] = axis[k] * sign;
            }
            add(at, surface, area, twoSided);
          }
        }
      };
      if (shape.kind == ShapeLightKind::Disc) {
        disc(0.0, 1.0, shape.twoSided);
        return sum;
      }
      if (shape.kind == ShapeLightKind::Rectangle || shape.kind == ShapeLightKind::Ellipse) {
        // cells of the unit square or the unit disc, stretched to the half extents along the tangents
        const auto ellipse = shape.kind == ShapeLightKind::Ellipse;
        constexpr int Cells = 500;
        for (int i = 0; i < Cells; ++i) {
          for (int j = 0; j < Cells; ++j) {
            const auto a = (i + 0.5) / Cells;
            const auto b = (j + 0.5) / Cells;
            const auto angle = 2.0 * std::numbers::pi * b;
            const auto across = ellipse ? a * std::cos(angle) : 2.0 * a - 1.0;
            const auto along = ellipse ? a * std::sin(angle) : 2.0 * b - 1.0;
            const auto area = (ellipse ? 2.0 * std::numbers::pi * a : 4.0) * r * h / (Cells * Cells);
            double at[3];
            for (int k = 0; k < 3; ++k) {
              at[k] = center[k] + across * r * tu[k] + along * h * tv[k];
            }
            add(at, axis, area, shape.twoSided);
          }
        }
        return sum;
      }
      disc(h, 1.0, false);
      disc(-h, -1.0, false);
      constexpr int Lengths = 600;
      for (int i = 0; i < Lengths; ++i) {
        const auto along = -h + 2.0 * h * (i + 0.5) / Lengths;
        for (int j = 0; j < Sectors; ++j) {
          const auto angle = 2.0 * std::numbers::pi * (j + 0.5) / Sectors;
          double at[3], surface[3];
          for (int k = 0; k < 3; ++k) {
            surface[k] = std::cos(angle) * tu[k] + std::sin(angle) * tv[k];
            at[k] = center[k] + axis[k] * along + r * surface[k];
          }
          add(at, surface, 2.0 * h / Lengths * 2.0 * std::numbers::pi * r / Sectors, false);
        }
      }
      return sum;
    }

    static void assertMatches(const LightInfo &light, const Float4 &point, const Float4 &normal, const wchar_t *what) {
      const auto patch = SpotLightPatch(light, point, normal);
      const auto expected = reference(light, point, normal);
      Assert::IsTrue(expected > 0.0, L"the reference sees the shape", LINE_INFO());
      Assert::AreEqual(expected, static_cast<double>(patch.projectedSolidAngle), 0.01 * expected, what, LINE_INFO());
    }

  public:
    TEST_METHOD(aDiscLightsAsItsPolygon) {
      const auto up = OneY<Float4>();
      for (const auto &point :
           {OneW<Float4>(), Float4(static_cast<Float>(1.2), Half<Float>(), static_cast<Float>(-0.4), One<Float>())}) {
        assertMatches(discLight(), point, up, L"below it");
      }
      assertMatches(
          discLight(), Float4(Zero<Float>(), One<Float>(), Zero<Float>(), One<Float>()),
          normalize3(Float4(One<Float>(), static_cast<Float>(0.2), Zero<Float>(), Zero<Float>())),
          L"the horizon cutting"
      );
      // above it: a one-sided disc shows nothing there, a two-sided one its other side
      Assert::AreEqual(
          Zero<Float>(),
          SpotLightPatch(discLight(), Float4(Zero<Float>(), static_cast<Float>(3), Zero<Float>(), One<Float>()), -up)
              .totalArea,
          Zero<Float>(), L"behind it", LINE_INFO()
      );
      assertMatches(
          discLight(true),
          Float4(static_cast<Float>(0.2), static_cast<Float>(3), static_cast<Float>(0.1), One<Float>()), -up,
          L"its back"
      );
    }

    TEST_METHOD(aRectangleAndAnEllipseLightAsTheirOutlines) {
      const auto up = OneY<Float4>();
      for (const auto kind : {ShapeLightKind::Rectangle, ShapeLightKind::Ellipse}) {
        for (const auto &point :
             {OneW<Float4>(), Float4(static_cast<Float>(1.2), Half<Float>(), static_cast<Float>(-0.4), One<Float>()),
              Float4(static_cast<Float>(0.1), static_cast<Float>(1.8), static_cast<Float>(0.05), One<Float>())}) {
          assertMatches(flatLight(kind), point, up, L"below it");
        }
        assertMatches(
            flatLight(kind), Float4(Zero<Float>(), One<Float>(), Zero<Float>(), One<Float>()),
            normalize3(Float4(One<Float>(), static_cast<Float>(0.2), Zero<Float>(), Zero<Float>())),
            L"the horizon cutting"
        );
        Assert::AreEqual(
            Zero<Float>(),
            SpotLightPatch(flatLight(kind), Float4(Zero<Float>(), static_cast<Float>(3), Zero<Float>(), One<Float>()),
                           -up)
                .totalArea,
            Zero<Float>(), L"behind it", LINE_INFO()
        );
        assertMatches(
            flatLight(kind, true),
            Float4(static_cast<Float>(0.2), static_cast<Float>(3), static_cast<Float>(0.1), One<Float>()), -up,
            L"its back"
        );
      }
    }

    TEST_METHOD(aRectangleAndAnEllipseGlowWithinTheirExtents) {
      const auto tolerance = static_cast<Float>(1e-4);
      const auto at = [](const Float u, const Float v) { return Float4(u, Zero<Float>(), v, Zero<Float>()); };
      const auto rectangle = *flatLight(ShapeLightKind::Rectangle).shape;
      const auto ellipse = *flatLight(ShapeLightKind::Ellipse).shape;
      const auto fromBelow = OneY<Float4>();
      // (0.35, 0.12): within the rectangle, beyond the ellipse (0.35^2 / 0.16 + 0.12^2 / 0.0225 = 1.4)
      Assert::IsTrue(rectangle.glowsAt(at(static_cast<Float>(0.35), static_cast<Float>(0.12)), fromBelow, tolerance),
                     L"the rectangle's corner", LINE_INFO());
      Assert::IsFalse(ellipse.glowsAt(at(static_cast<Float>(0.35), static_cast<Float>(0.12)), fromBelow, tolerance),
                      L"beyond the ellipse", LINE_INFO());
      Assert::IsTrue(ellipse.glowsAt(at(static_cast<Float>(0.39), Zero<Float>()), fromBelow, tolerance),
                     L"along the ellipse's long axis", LINE_INFO());
      Assert::IsTrue(ellipse.glowsAt(at(static_cast<Float>(0.2), static_cast<Float>(0.1)), fromBelow, tolerance),
                     L"within the ellipse", LINE_INFO());
      for (const auto &shape : {rectangle, ellipse}) {
        Assert::IsFalse(shape.glowsAt(at(static_cast<Float>(0.41), Zero<Float>()), fromBelow, tolerance),
                        L"beyond its length", LINE_INFO());
        Assert::IsFalse(shape.glowsAt(at(Zero<Float>(), static_cast<Float>(0.16)), fromBelow, tolerance),
                        L"beyond its width", LINE_INFO());
        Assert::IsFalse(shape.glowsAt(at(static_cast<Float>(0.1), Zero<Float>()), -fromBelow, tolerance),
                        L"from behind", LINE_INFO());
        Assert::IsFalse(
            shape.glowsAt(
                Float4(static_cast<Float>(0.1), static_cast<Float>(0.01), Zero<Float>(), Zero<Float>()), fromBelow,
                tolerance
            ),
            L"off its plane", LINE_INFO()
        );
      }
      auto twoSided = *flatLight(ShapeLightKind::Rectangle, true).shape;
      Assert::IsTrue(twoSided.glowsAt(at(static_cast<Float>(0.1), Zero<Float>()), -fromBelow, tolerance),
                     L"a two-sided one's back", LINE_INFO());

      Assert::AreEqual(static_cast<Float>(0.24), rectangle.emittingArea(), static_cast<Float>(1e-6),
                       L"the rectangle's area", LINE_INFO());
      Assert::AreEqual(static_cast<Float>(0.48), twoSided.emittingArea(), static_cast<Float>(1e-6),
                       L"both sides", LINE_INFO());
      Assert::AreEqual(std::numbers::pi_v<Float> * static_cast<Float>(0.06), ellipse.emittingArea(),
                       static_cast<Float>(1e-6), L"the ellipse's area", LINE_INFO());
      Assert::AreEqual(static_cast<Float>(0.4), ellipse.boundingRadius(), static_cast<Float>(1e-6),
                       L"the ellipse's longer half axis", LINE_INFO());
      Assert::AreEqual(std::sqrt(static_cast<Float>(0.1825)), rectangle.boundingRadius(), static_cast<Float>(1e-6),
                       L"the rectangle's half diagonal", LINE_INFO());
      Assert::AreEqual(static_cast<Float>(0.4), x(rectangle.longestHalfExtent()), static_cast<Float>(1e-6),
                       L"its longer side, along the first tangent", LINE_INFO());
      auto upright = rectangle;
      upright.halfLength = static_cast<Float>(0.7);
      Assert::AreEqual(static_cast<Float>(0.7), length3(upright.longestHalfExtent()), static_cast<Float>(1e-6),
                       L"along the second tangent where that is longer", LINE_INFO());
    }

    TEST_METHOD(aTubeLightsAsItsSilhouette) {
      const auto up = OneY<Float4>();
      // below it, obliquely, near it, beyond a cap (its end and its side both show), along its axis beyond a cap (only
      // the cap)
      assertMatches(tubeLight(), OneW<Float4>(), up, L"below it");
      assertMatches(
          tubeLight(), Float4(static_cast<Float>(0.4), One<Float>(), static_cast<Float>(0.6), One<Float>()),
          normalize3(Float4(Zero<Float>(), One<Float>(), -Half<Float>(), Zero<Float>())), L"obliquely"
      );
      assertMatches(
          tubeLight(), Float4(static_cast<Float>(0.2), static_cast<Float>(1.7), Zero<Float>(), One<Float>()), up,
          L"near it"
      );
      assertMatches(
          tubeLight(), Float4(OneHalf<Float>(), static_cast<Float>(1.2), static_cast<Float>(0.3), One<Float>()),
          normalize3(Float4(NegativeOne<Float>(), One<Float>(), Zero<Float>(), Zero<Float>())), L"beyond a cap"
      );
      assertMatches(
          tubeLight(), Float4(OneHalf<Float>(), static_cast<Float>(2.02), static_cast<Float>(0.03), One<Float>()),
          -OneX<Float4>(), L"along its axis"
      );
    }

    TEST_METHOD(aTubesOutlineIsTheHullOfItsCaps) {
      // tubes of several proportions seen from points beside them, beyond their caps (outside the radius), near and
      // far, the whole tube above the horizon: the outline is the convex hull of the caps' polygons (32 corners each,
      // the disc's area) projected onto the plane through the axis, counterclockwise from its corner of the least u
      constexpr double Edges = 32.0;
      const auto cornerRadius = std::sqrt(2.0 * std::numbers::pi / (Edges * std::sin(2.0 * std::numbers::pi / Edges)));
      const double proportions[][2] = {{0.1, 0.5}, {0.02, 1.5}, {0.4, 0.1}, {0.25, 0.25}};
      const double alongs[] = {0.0, 0.4, -0.95, 1.3, -2.5};
      const double angles[] = {0.3, 1.9, 4.0};
      auto checked = 0;
      for (const auto &[r, h] : proportions) {
        const auto light = tubeLight(static_cast<Float>(r), static_cast<Float>(h));
        double center[3], tu[3], tv[3];
        components(light.position, center);
        components(light.shape->tangentU, tu);
        components(light.shape->tangentV, tv);
        const double distances[] = {1.5 * r, 3.0 * r, 2.0 * (h + r), 6.0 * (h + r)};
        for (const auto alongFactor : alongs) {
          for (const auto distance : distances) {
            for (const auto angle : angles) {
              const auto along = alongFactor * h;
              if (along * along + distance * distance < 1.1 * (h * h + r * r)) {
                continue;
              }
              double offset[3] = {along, distance * std::cos(angle), distance * std::sin(angle)};
              const auto point = light.position
                  + Float4(static_cast<Float>(offset[0]), static_cast<Float>(offset[1]), static_cast<Float>(offset[2]),
                           Zero<Float>());
              const auto patch = SpotLightPatch(light, point, -normalize3(zeroW(point - light.position)));
              double p[3], u[3], v[3], n[3];
              components(point, p);
              components(patch.tangentU, u);
              components(patch.tangentV, v);
              components(patch.normal, n);
              // the caps' corners projected from the point onto the plane through the center (normal n), around the
              // center
              std::vector<std::pair<double, double>> corners;
              for (const auto cap : {-1.0, 1.0}) {
                for (int i = 0; i < static_cast<int>(Edges); ++i) {
                  const auto theta = 2.0 * std::numbers::pi * i / Edges;
                  double fromPoint[3], toCenter[3];
                  for (int k = 0; k < 3; ++k) {
                    const auto corner = center[k] + (k == 0 ? cap * h : 0.0)
                        + r * cornerRadius * (std::cos(theta) * tu[k] + std::sin(theta) * tv[k]);
                    fromPoint[k] = corner - p[k];
                    toCenter[k] = center[k] - p[k];
                  }
                  const auto scale = dot(toCenter, n) / dot(fromPoint, n);
                  double onPlane[3];
                  for (int k = 0; k < 3; ++k) {
                    onPlane[k] = fromPoint[k] * scale - toCenter[k];
                  }
                  corners.emplace_back(dot(onPlane, u), dot(onPlane, v));
                }
              }
              auto extent = 0.0;
              for (const auto &[cu, cv] : corners) {
                extent = std::max({extent, std::abs(cu), std::abs(cv)});
              }
              const auto tolerance = 1e-4 * extent;
              const auto count = patch.vertexCount;
              Assert::IsTrue(count >= 3, L"an outline", LINE_INFO());
              const auto at = [&](const ASizeT index) {
                return std::pair{
                    static_cast<double>(patch.u[index % count]), static_cast<double>(patch.v[index % count])
                };
              };
              for (ASizeT i = 0; i < count; ++i) {
                const auto [au, av] = at(i);
                const auto [bu, bv] = at(i + 1);
                const auto [cu, cv] = at(i + 2);
                Assert::IsTrue((bu - au) * (cv - av) - (bv - av) * (cu - au) > -tolerance * tolerance,
                               L"convex, counterclockwise", LINE_INFO());
                Assert::IsTrue(au >= static_cast<double>(patch.u[0]), L"from the corner of the least u", LINE_INFO());
                auto nearest = std::numeric_limits<double>::max();
                for (const auto &[qu, qv] : corners) {
                  nearest = std::min(nearest, std::hypot(qu - au, qv - av));
                }
                Assert::IsTrue(nearest < tolerance, L"its corners are the caps'", LINE_INFO());
                const auto length = std::hypot(bu - au, bv - av);
                for (const auto &[qu, qv] : corners) {
                  Assert::IsTrue((bu - au) * (qv - av) - (bv - av) * (qu - au) > -tolerance * length,
                                 L"it holds every corner", LINE_INFO());
                }
              }
              ++checked;
            }
          }
        }
      }
      Assert::IsTrue(checked > 100, L"enough points", LINE_INFO());
    }

    TEST_METHOD(beyondACapAtTheRadiusItLightsAsTheCap) {
      // a tube as the Lamps scene's (radius 0.015, 0.7 long) and points on a wall beyond a cap, facing it, just outside
      // the radius: within the reach of the caps' polygon corners (the radius times 1.0032), which lie behind such a
      // point and would project to the wrong side; it sees the cap, the side edge-on
      const auto light = tubeLight(static_cast<Float>(0.015), static_cast<Float>(0.35));
      const double beyond[] = {0.05, 0.4, 1.5};
      const double across[] = {1.0005, 1.001, 1.002, 1.003};
      for (const auto distance : beyond) {
        for (const auto factor : across) {
          const auto offset = 0.015 * factor;
          const auto point = light.position
              + Float4(static_cast<Float>(-0.35 - distance), static_cast<Float>(offset * 0.6),
                       static_cast<Float>(offset * 0.8), Zero<Float>());
          assertMatches(light, point, OneX<Float4>(), L"beyond a cap, at the radius");
        }
      }
    }

    TEST_METHOD(shadowRaysEndWhereTheyEnterTheTube) {
      const auto light = tubeLight();
      const auto point = Float4(static_cast<Float>(0.1), Zero<Float>(), static_cast<Float>(0.2), One<Float>());
      const auto patch = SpotLightPatch(light, point, OneY<Float4>());
      Float8 xiX, xiY;
      alignas(YMM_ALIGNMENT)
          Float lanesX[Float8::SIZE] = {static_cast<Float>(0.1), static_cast<Float>(0.3), Half<Float>(),
                                        static_cast<Float>(0.7), static_cast<Float>(0.9), static_cast<Float>(0.2),
                                        static_cast<Float>(0.6), static_cast<Float>(0.95)};
      alignas(YMM_ALIGNMENT)
          Float lanesY[Float8::SIZE] = {Half<Float>(),           static_cast<Float>(0.2), static_cast<Float>(0.8),
                                        static_cast<Float>(0.4), static_cast<Float>(0.6), static_cast<Float>(0.9),
                                        static_cast<Float>(0.1), static_cast<Float>(0.3)};
      xiX = Float8(lanesX);
      xiY = Float8(lanesY);
      const auto toPoints = patch.samplePoints(xiX, xiY);
      const auto directions = normalize(toPoints);
      alignas(YMM_ALIGNMENT) Float distances[Float8::SIZE];
      store(patch.shutterDistances(directions), distances);
      Float3 lanes[Float3x8::SIZE_SOA];
      store(directions, lanes);
      for (ASizeT lane = 0; lane < Float8::SIZE; ++lane) {
        const auto end = point + convert<Float4>(lanes[lane]) * distances[lane] - light.position;
        // on the tube's surface: its distance from the axis (x) the radius (beside it where a ray grazes it)
        const auto across = std::sqrt(sqr(y(end)) + sqr(z(end)));
        Assert::AreEqual(static_cast<Float>(0.1), across, static_cast<Float>(1e-3), L"on its side", LINE_INFO());
      }
    }

    TEST_METHOD(itGlowsOnItsSurfaceTowardsTheRay) {
      const auto tube = *tubeLight().shape;
      Assert::IsTrue(
          tube.glowsAt(
              Float4(static_cast<Float>(0.2), static_cast<Float>(-0.1), Zero<Float>(), Zero<Float>()), OneY<Float4>(),
              static_cast<Float>(1e-4)
          ),
          L"its side", LINE_INFO()
      );
      Assert::IsTrue(
          tube.glowsAt(
              Float4(Half<Float>(), static_cast<Float>(0.03), static_cast<Float>(0.04), Zero<Float>()), -OneX<Float4>(),
              static_cast<Float>(1e-4)
          ),
          L"its cap", LINE_INFO()
      );
      Assert::IsFalse(
          tube.glowsAt(
              Float4(static_cast<Float>(0.2), static_cast<Float>(-0.2), Zero<Float>(), Zero<Float>()), OneY<Float4>(),
              static_cast<Float>(1e-4)
          ),
          L"beside it", LINE_INFO()
      );
      const auto disc = *discLight().shape;
      Assert::IsTrue(
          disc.glowsAt(
              Float4(static_cast<Float>(0.1), Zero<Float>(), static_cast<Float>(0.1), Zero<Float>()), OneY<Float4>(),
              static_cast<Float>(1e-4)
          ),
          L"from below", LINE_INFO()
      );
      Assert::IsFalse(
          disc.glowsAt(
              Float4(static_cast<Float>(0.1), Zero<Float>(), static_cast<Float>(0.1), Zero<Float>()), -OneY<Float4>(),
              static_cast<Float>(1e-4)
          ),
          L"from above", LINE_INFO()
      );
      Assert::AreEqual(
          std::numbers::pi_v<Float> * static_cast<Float>(0.09), disc.emittingArea(), static_cast<Float>(1e-6),
          L"one side's area", LINE_INFO()
      );
      Assert::AreEqual(
          Two<Float>() * std::numbers::pi_v<Float> * static_cast<Float>(0.1) * static_cast<Float>(1.1),
          tube.emittingArea(), static_cast<Float>(1e-5), L"side and caps", LINE_INFO()
      );
    }
  };
}
