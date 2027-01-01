#include "raytracing_tests.h"

#include <raytracing/common/float_array.h>
#include <raytracing/geometry/forms/goursat_facets.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <numbers>
#include <utility>
#include <vector>

namespace raytracer::test {
  TEST_CLASS(GoursatFacetsTest) {
    static double areaOf(const std::vector<Facet> &facets) {
      auto area = 0.0;
      for (const auto &facet : facets) {
        area += 0.5 * static_cast<double>(length3(cross3(facet.v1 - facet.v0, facet.v2 - facet.v0)));
      }
      return area;
    }

    // Signed by the facets' windings (Gauss)
    static double volumeOf(const std::vector<Facet> &facets) {
      auto volume = 0.0;
      for (const auto &facet : facets) {
        volume += static_cast<double>(dot3(facet.v0, cross3(facet.v1, facet.v2))) / 6.0;
      }
      return volume;
    }

    // The volume by rays along x, from their entries and exits
    static double tracedVolume(const Goursat &goursat) {
      constexpr int Steps = 200;
      auto volume = 0.0;
      for (auto row = 0; row < Steps; ++row) {
        for (auto column = 0; column < Steps; ++column) {
          const auto y = 2.0 * (row + 0.5) / Steps - 1.0;
          const auto z = 2.0 * (column + 0.5) / Steps - 1.0;
          // (x^2 - h)^2 <= r^2 - (y^2 - h)^2 - (z^2 - h)^2
          const auto h = static_cast<double>(goursat.geometry.hollowness);
          const auto left =
              static_cast<double>(goursat.geometry.squaredRadius) - std::pow(y * y - h, 2) - std::pow(z * z - h, 2);
          if (left > 0.0) {
            const auto outer = std::sqrt(std::max(h + std::sqrt(left), 0.0));
            const auto inner = std::sqrt(std::max(h - std::sqrt(left), 0.0));
            volume += 2.0 * (outer - inner) * 4.0 / (Steps * Steps);
          }
        }
      }
      return volume;
    }

  public:
    TEST_METHOD(theirCornersLieOnTheSurface) {
      for (const auto hollowness : floatArray({-1.0, 0.0, 0.3, 0.45, 0.7})) {
        const Goursat goursat(hollowness);
        for (const auto &facet : goursatFacets(goursat, 12, 2)) {
          for (const auto &corner : {facet.v0, facet.v1, facet.v2}) {
            const auto beyond = corner * corner - Float4(hollowness);
            Assert::AreEqual(
                goursat.geometry.squaredRadius, dot3(beyond, beyond), static_cast<Float>(2e-5), L"a corner",
                LINE_INFO()
            );
          }
        }
      }
    }

    TEST_METHOD(thereAreSoManyOfThem) {
      Assert::AreEqual(size_t{8 * 12 * 3}, goursatFacets(Goursat(Zero<Float>()), 12, 2).size(), L"closed", LINE_INFO());
      Assert::AreEqual(
          size_t{8 * 12 * 3}, goursatFacets(Goursat(static_cast<Float>(0.39)), 12, 2).size(), L"no cavity's",
          LINE_INFO()
      );
      Assert::AreEqual(
          size_t{2 * 8 * 12 * 3}, goursatFacets(Goursat(static_cast<Float>(0.45)), 12, 2).size(), L"open", LINE_INFO()
      );
    }

    // Closed, and wound counterclockwise as seen from outside
    TEST_METHOD(theyEncloseTheSolid) {
      for (const auto hollowness : floatArray({-1.0, 0.0, 0.3, 0.45, 0.7})) {
        const Goursat goursat(hollowness);
        const auto expected = tracedVolume(goursat);
        Assert::AreEqual(expected, volumeOf(goursatFacets(goursat, 96, 16)), 0.01 * expected, L"volume", LINE_INFO());
      }
    }

    // Every edge is run along once each way: by the facets beside it in its octant, across an octant's side, around
    // an axis and across a hole's rim, where the outer and the inner sheet meet. (By 12 meridians the surface of the
    // hollowness 0.45 had 24 open loops there, and by 4, 5 or 8 a closed one a hole around two of the axes)
    TEST_METHOD(theyLeaveNoGaps) {
      using Point = std::array<long long, 3>;
      const auto pointOf = [](const Float4 &corner) {
        return Point{
            std::llround(static_cast<double>(x(corner)) * 1e4), std::llround(static_cast<double>(y(corner)) * 1e4),
            std::llround(static_cast<double>(z(corner)) * 1e4)
        };
      };
      for (const auto hollowness : floatArray({-1.0, 0.0, 0.3, 0.42, 0.45, 0.48, 0.7})) {
        for (const auto around : {4, 5, 8, 12, 48}) {
          std::map<std::pair<Point, Point>, int> edges;
          const auto facets = goursatFacets(Goursat(hollowness), static_cast<ASizeT>(around), 2);
          for (const auto &facet : facets) {
            const std::array corners{pointOf(facet.v0), pointOf(facet.v1), pointOf(facet.v2)};
            for (auto corner = 0u; corner < 3u; ++corner) {
              const auto &from = corners[corner];
              const auto &to = corners[(corner + 1u) % 3u];
              if (from != to) {
                ++edges[{from, to}];
              }
            }
          }
          auto open = 0;
          for (const auto &[edge, count] : edges) {
            const auto back = edges.find({edge.second, edge.first});
            open += back == edges.end() || back->second != count ? 1 : 0;
          }
          Assert::AreEqual(0, open, L"edges with one side", LINE_INFO());
        }
      }
    }

    TEST_METHOD(finerOnesApproachItsArea) {
      for (const auto hollowness : floatArray({0.0, 0.45, 0.7})) {
        const Goursat goursat(hollowness);
        const auto coarse = areaOf(goursatFacets(goursat, 12, 2));
        const auto fine = areaOf(goursatFacets(goursat, 48, 8));
        const auto finest = areaOf(goursatFacets(goursat, 192, 32));
        Assert::AreEqual(finest, fine, 0.01 * finest, L"fine", LINE_INFO());
        Assert::AreEqual(finest, coarse, 0.12 * finest, L"coarse", LINE_INFO());
        Assert::IsTrue(coarse < fine, L"facets cut corners", LINE_INFO());
      }
    }
  };
}
