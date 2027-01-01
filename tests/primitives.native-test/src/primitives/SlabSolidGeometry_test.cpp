#include "primitives_tests.h"

#include "geometry_ray_checks.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <numbers>

namespace primitives::test {
  TEST_CLASS(SlabSolidGeometryTest) {
    // The solids by their faces' corners, as raytracing's forms build theirs

    // sqrt(3) / 2: the distance of the hexagonal prism's sides from the axis, half a side of the triangular one's
    static constexpr auto S = static_cast<Float>(std::numbers::sqrt3 / 2.0);

    // A prism of six sides around the y axis, its corners 1 from it
    static SlabSolidGeometry hexagonalPrism() {
      const auto H = Half<Float>();
      return SlabSolidGeometry({
          // the top and the bottom
          {{1, 1, 0}, {H, 1, -S}, {-H, 1, -S}, {-1, 1, 0}, {-H, 1, S}, {H, 1, S}},
          {{1, -1, 0}, {H, -1, S}, {-H, -1, S}, {-1, -1, 0}, {-H, -1, -S}, {H, -1, -S}},
          // the sides, each with the opposite one
          {{-H, -1, S}, {H, -1, S}, {H, 1, S}, {-H, 1, S}},
          {{H, -1, -S}, {-H, -1, -S}, {-H, 1, -S}, {H, 1, -S}},
          {{H, -1, S}, {1, -1, 0}, {1, 1, 0}, {H, 1, S}},
          {{-H, -1, -S}, {-1, -1, 0}, {-1, 1, 0}, {-H, 1, -S}},
          {{1, -1, 0}, {H, -1, -S}, {H, 1, -S}, {1, 1, 0}},
          {{-1, -1, 0}, {-H, -1, S}, {-H, 1, S}, {-1, 1, 0}},
      });
    }

    // The corners 1 from the center along the axes
    static SlabSolidGeometry octahedron() {
      return SlabSolidGeometry({
          // the upper faces, each with the opposite one below
          {{0, 1, 0}, {0, 0, 1}, {1, 0, 0}},
          {{0, -1, 0}, {-1, 0, 0}, {0, 0, -1}},
          {{0, 1, 0}, {1, 0, 0}, {0, 0, -1}},
          {{0, -1, 0}, {0, 0, 1}, {-1, 0, 0}},
          {{0, 1, 0}, {0, 0, -1}, {-1, 0, 0}},
          {{0, -1, 0}, {1, 0, 0}, {0, 0, 1}},
          {{0, 1, 0}, {-1, 0, 0}, {0, 0, 1}},
          {{0, -1, 0}, {0, 0, -1}, {1, 0, 0}},
      });
    }

    // Half a box: the triangles at z = +-1, then the bottom, the side towards -x and the slope, each of those a slab
    // of one plane
    static SlabSolidGeometry wedge() {
      return SlabSolidGeometry({
          // the triangles towards +z and -z
          {{-1, -1, 1}, {1, -1, 1}, {-1, 1, 1}},
          {{-1, -1, -1}, {-1, 1, -1}, {1, -1, -1}},
          // the bottom, the side towards -x and the slope
          {{-1, -1, -1}, {1, -1, -1}, {1, -1, 1}, {-1, -1, 1}},
          {},
          {{-1, -1, -1}, {-1, -1, 1}, {-1, 1, 1}, {-1, 1, -1}},
          {},
          {{1, -1, 1}, {1, -1, -1}, {-1, 1, -1}, {-1, 1, 1}},
          {},
      });
    }

    // A prism of three sides around the y axis, its corners 1 from it and one of them towards -z
    static SlabSolidGeometry triangularPrism() {
      const auto H = Half<Float>();
      return SlabSolidGeometry({
          // the top and the bottom
          {{0, 1, -1}, {-S, 1, H}, {S, 1, H}},
          {{0, -1, -1}, {S, -1, H}, {-S, -1, H}},
          // the sides, none of which has an opposite one
          {{-S, -1, H}, {S, -1, H}, {S, 1, H}, {-S, 1, H}},
          {},
          {{S, -1, H}, {0, -1, -1}, {0, 1, -1}, {S, 1, H}},
          {},
          {{0, -1, -1}, {-S, -1, H}, {-S, 1, H}, {0, 1, -1}},
          {},
      });
    }

    static GeometryProbe probeOf(const SlabSolidGeometry &geometry) {
      return {
          bounding(geometry), [=](const Float4 &point) { return signedDistance(geometry, point); },
          [=](const RayCast &rayCast, const Size2::ValueType originId) {
            const auto [distance, face] = nearestIntersection(rayCast, geometry, originId);
            return GeometryProbe::Hit{distance, normalAt(geometry, face)};
          },
          [=](const Ray &ray) { return crossings(ray, geometry).span; }
      };
    }

    // Inigo Quilez' exact sdHexPrism (https://iquilezles.org/articles/distfunctions/) for the prism above: its axis
    // along y, its sides sqrt(3) / 2 from it and two of them across z, from y = -1 to 1
    static double hexagonalPrismDistance(const double x, const double y, const double z) {
      constexpr auto side = std::numbers::sqrt3 / 2.0;
      constexpr auto kx = -side;
      constexpr auto ky = 0.5;
      constexpr auto kz = 1.0 / std::numbers::sqrt3;
      auto px = std::abs(x);
      auto py = std::abs(z);
      const auto pz = std::abs(y);
      const auto fold = 2.0 * std::min(kx * px + ky * py, 0.0);
      px -= fold * kx;
      py -= fold * ky;
      const auto across = std::hypot(px - std::clamp(px, -kz * side, kz * side), py - side);
      const auto dx = py < side ? -across : across;
      const auto dy = pz - 1.0;
      return std::min(std::max(dx, dy), 0.0) + std::hypot(std::max(dx, 0.0), std::max(dy, 0.0));
    }

    // His exact sdOctahedron for the octahedron above
    static double octahedronDistance(const double x, const double y, const double z) {
      const auto px = std::abs(x);
      const auto py = std::abs(y);
      const auto pz = std::abs(z);
      const auto m = px + py + pz - 1.0;
      const auto edge = [](const double qx, const double qy, const double qz) {
        const auto k = std::clamp(0.5 * (qz - qy + 1.0), 0.0, 1.0);
        return std::hypot(qx, qy - 1.0 + k, qz - k);
      };
      if (3.0 * px < m) {
        return edge(px, py, pz);
      }
      if (3.0 * py < m) {
        return edge(py, pz, px);
      }
      if (3.0 * pz < m) {
        return edge(pz, px, py);
      }
      return m * std::sqrt(1.0 / 3.0);
    }

    // The solid's distance against the reference's at points spread over the cube from -2.5 to 2.5 (the multiples of
    // irrational numbers), inside the solid and outside: beside its faces, beyond its edges and its corners
    static void assertDistancesMatch(
        const SlabSolidGeometry &geometry, double (*const reference)(double, double, double), const wchar_t *name
    ) {
      auto inside = 0;
      for (auto index = 1; index <= 600; ++index) {
        const auto coordinate = [&](const double step) {
          const auto value = step * index;
          return static_cast<Float>(5.0 * (value - std::floor(value)) - 2.5);
        };
        // the nearer points, so that enough of them lie inside
        const auto scale = index % 3 == 0 ? static_cast<Float>(0.3) : One<Float>();
        const auto x = scale * coordinate(0.8191725134);
        const auto y = scale * coordinate(0.6710436067);
        const auto z = scale * coordinate(0.5497004779);
        const auto expected = reference(x, y, z);
        inside += expected < 0.0 ? 1 : 0;
        Assert::AreEqual(
            static_cast<Float>(expected), signedDistance(geometry, Float4(x, y, z, One<Float>())),
            static_cast<Float>(32) * std::numeric_limits<Float>::epsilon(), name, LINE_INFO()
        );
      }
      Assert::IsTrue(inside > 50 && inside < 550, L"points inside and outside", LINE_INFO());
    }

  public:
    TEST_METHOD(signedDistanceIsExactInsideAndBesideAFace) {
      const auto geometry = octahedron();
      const auto third = static_cast<Float>(std::sqrt(1.0 / 3.0));
      assertDistance(-third, signedDistance(geometry, at(0, 0, 0)), L"the center");
      assertDistance(Zero<Float>(), signedDistance(geometry, at(0, 0, -1)), L"a corner");
      assertDistance(Zero<Float>(), signedDistance(geometry, at(0.25, -0.5, 0.25)), L"on a face");
      assertDistance(Two<Float>() * third, signedDistance(geometry, at(1, 1, 1)), L"before a face");
      const auto probe = probeOf(geometry);
      assertUnitGradient(probe.distance, at(0.2, 0.1, -0.15), L"inside");
      assertUnitGradient(probe.distance, at(1, 0.8, -1.2), L"before a face");

      // a slab of one plane has no other side
      const auto half = wedge();
      assertDistance(-Half<Float>(), signedDistance(half, at(-0.5, -0.5, 0)), L"in the wedge, below its slope");
      assertDistance(static_cast<Float>(3), signedDistance(half, at(0, -4, 0)), L"below the wedge");
    }

    TEST_METHOD(signedDistanceIsExactBeyondEdgesAndCorners) {
      // a corner is 1 away, each of its four planes less
      const auto eight = octahedron();
      assertDistance(One<Float>(), signedDistance(eight, at(0, 2, 0)), L"beyond the octahedron's corner");
      assertDistance(
          static_cast<Float>(std::sqrt(0.5)), signedDistance(eight, at(1, 1, 0)), L"beyond the octahedron's edge"
      );
      const auto six = hexagonalPrism();
      assertDistance(One<Float>(), signedDistance(six, at(2, 0.5, 0)), L"beyond the prism's upright edge");
      assertDistance(
          static_cast<Float>(std::sqrt(2.0)), signedDistance(six, at(2, -2, 0)), L"beyond the prism's corner"
      );
      const auto half = wedge();
      assertDistance(
          static_cast<Float>(std::sqrt(2.0)), signedDistance(half, at(2, -2, 0)), L"beyond the wedge's sharp edge"
      );
      assertDistance(
          static_cast<Float>(std::sqrt(3.0)), signedDistance(half, at(-2, 2, 2)), L"beyond the wedge's corner"
      );
      const auto three = triangularPrism();
      assertDistance(
          static_cast<Float>(std::sqrt(2.0)), signedDistance(three, at(0, 2, -2)), L"beyond the prism's corner"
      );

      // the distance from the nearest point of an edge or a corner
      for (const auto &solid : {hexagonalPrism(), octahedron(), wedge(), triangularPrism()}) {
        const auto probe = probeOf(solid);
        assertUnitGradient(probe.distance, at(0.3, 2.2, 0.1), L"above");
        assertUnitGradient(probe.distance, at(1.9, 1.7, 0.2), L"beyond an edge");
        assertUnitGradient(probe.distance, at(-1.8, -1.6, 2.1), L"beyond a corner");
        assertUnitGradient(probe.distance, at(0.4, -1.3, -2.4), L"beyond another");
        assertNeverSteeperThanOne(probe);
      }
    }

    TEST_METHOD(signedDistanceIsTheHexagonalPrismsAndTheOctahedronsExactOne) {
      assertDistancesMatch(hexagonalPrism(), hexagonalPrismDistance, L"hexagonal prism");
      assertDistancesMatch(octahedron(), octahedronDistance, L"octahedron");
    }

    TEST_METHOD(aRayInAFacesPlaneIsInsideTheSameBothWays) {
      // from the foot of each slab's upper face, along it: by the clamped reciprocal it left the solid where it starts
      for (const auto &solid : {hexagonalPrism(), octahedron()}) {
        const auto spanOf = [&](const Ray &ray) { return crossings(ray, solid).span; };
        for (auto slab = Zero<ASizeT>(); slab < 3; ++slab) {
          const Float4 normal(
              solid.laneNormals.row0[slab], solid.laneNormals.row1[slab], solid.laneNormals.row2[slab], Zero<Float>()
          );
          const auto foot = oneW(normal * Float4(solid.highest[slab]));
          const auto aside = vectorization::abs(y(normal)) < Half<Float>() ? OneY<Float4>() : OneX<Float4>();
          const auto along = normalize3(cross3(normal, aside));
          assertSameSpanBothWays(spanOf, foot, along, L"in a face's plane");
          // a graze: it hits or misses by the rounding of the foot's height, but never half of the face
          const auto span = spanOf(Ray(foot, along));
          Assert::IsTrue(
              x(span) > y(span) || (x(span) < Zero<Float>() && y(span) > Zero<Float>()), L"across the face or past it",
              LINE_INFO()
          );
        }
      }
    }

    TEST_METHOD(matchesItsSignedDistance) {
      for (const auto &solid : {hexagonalPrism(), octahedron(), wedge(), triangularPrism()}) {
        assertMatchesSignedDistance(probeOf(solid));
      }
    }
  };
}
