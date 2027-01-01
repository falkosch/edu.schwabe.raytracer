#include "shading_tests.h"

#include <cmath>

namespace shading::test {
  TEST_CLASS(ApertureShapeTest) {
    static constexpr auto FullTurn = 2.0 * 3.14159265358979323846;

    [[nodiscard]] static Float4 cellCenter(const int i, const int j, const int n) {
      return Float4(
          (static_cast<Float>(i) + Half<Float>()) / static_cast<Float>(n),
          (static_cast<Float>(j) + Half<Float>()) / static_cast<Float>(n), Zero<Float>(), Zero<Float>()
      );
    }

    // How far the point lies beyond the opening's outline (above 0: outside)
    [[nodiscard]] static double beyond(const ApertureShape &shape, const Float4 &point) {
      const auto px = static_cast<double>(x(point));
      const auto py = static_cast<double>(y(point));
      if (shape.isRound()) {
        return std::sqrt(px * px + py * py) - 1.0;
      }
      auto most = -1.0;
      const auto &corners = shape.corners();
      for (size_t edge = 0; edge + 1 < corners.size(); ++edge) {
        // the edge's outward normal: towards its middle
        const auto mx = 0.5 * (static_cast<double>(x(corners[edge])) + static_cast<double>(x(corners[edge + 1])));
        const auto my = 0.5 * (static_cast<double>(y(corners[edge])) + static_cast<double>(y(corners[edge + 1])));
        const auto apothem = std::sqrt(mx * mx + my * my);
        most = std::max(most, (px * mx + py * my) / apothem - apothem);
      }
      return most;
    }

  public:
    TEST_METHOD(aCircleBelowThreeBlades) {
      for (const auto blades : {0u, 1u, 2u}) {
        const auto shape = ApertureShape(blades);
        Assert::IsTrue(shape.isRound(), L"round", LINE_INFO());
        Assert::AreEqual(0u, shape.blades(), L"no blades", LINE_INFO());
        Assert::AreEqual(Pi<Float>(), shape.area(), static_cast<Float>(1e-6), L"area", LINE_INFO());
      }
      const auto hexagon = ApertureShape(6u);
      Assert::IsFalse(hexagon.isRound(), L"a polygon", LINE_INFO());
      Assert::AreEqual(6u, hexagon.blades(), L"blades", LINE_INFO());
      Assert::AreEqual(size_t{7}, hexagon.corners().size(), L"corners, the first twice", LINE_INFO());
      Assert::AreEqual(
          static_cast<Float>(1.5 * std::sqrt(3.0)), hexagon.area(), static_cast<Float>(1e-6), L"area", LINE_INFO()
      );
    }

    TEST_METHOD(theCenterOfTheSquareIsTheMiddle) {
      for (const auto blades : {0u, 3u, 6u, 7u}) {
        const auto point = ApertureShape(blades).point(Half<Float4>());
        Assert::AreEqual(Zero<Float>(), x(point), L"x", LINE_INFO());
        Assert::AreEqual(Zero<Float>(), y(point), L"y", LINE_INFO());
      }
    }

    TEST_METHOD(pointsFillTheOpeningEvenly) {
      // over a regular polygon with its corners on the unit circle the mean squared radius is (2 + cos(turn / n)) / 6,
      // half of it along each axis; a circle's is 1/2
      constexpr auto n = 256;
      for (const auto blades : {0u, 3u, 4u, 5u, 6u, 7u, 9u, 16u}) {
        for (const auto rotation : {Zero<Float>(), static_cast<Float>(0.3)}) {
          const auto shape = ApertureShape(blades, rotation);
          auto sumX = 0.0, sumY = 0.0, sumXX = 0.0, sumYY = 0.0, farthest = -1.0;
          for (auto i = 0; i < n; ++i) {
            for (auto j = 0; j < n; ++j) {
              const auto point = shape.point(cellCenter(i, j, n));
              Assert::AreEqual(Zero<Float>(), z(point), L"z", LINE_INFO());
              Assert::AreEqual(Zero<Float>(), w(point), L"w", LINE_INFO());
              const auto px = static_cast<double>(x(point));
              const auto py = static_cast<double>(y(point));
              sumX += px;
              sumY += py;
              sumXX += px * px;
              sumYY += py * py;
              farthest = std::max(farthest, beyond(shape, point));
            }
          }
          const auto count = static_cast<double>(n * n);
          const auto squaredRadius = blades < 3u ? 0.5 : (2.0 + std::cos(FullTurn / blades)) / 6.0;
          Assert::IsTrue(farthest < 1e-5, L"inside the outline", LINE_INFO());
          Assert::IsTrue(farthest > -0.02, L"up to the outline", LINE_INFO());
          Assert::AreEqual(0.0, sumX / count, 1e-4, L"mean x", LINE_INFO());
          Assert::AreEqual(0.0, sumY / count, 1e-4, L"mean y", LINE_INFO());
          Assert::AreEqual(0.5 * squaredRadius, sumXX / count, 1e-4, L"mean x^2", LINE_INFO());
          Assert::AreEqual(0.5 * squaredRadius, sumYY / count, 1e-4, L"mean y^2", LINE_INFO());
        }
      }
    }

    TEST_METHOD(equalPartsOfTheOpeningGetEqualSharesOfThePoints) {
      // the part right of a vertical line: its share of the points against its share of the area, which the area of
      // the polygon cut at the line gives (a hexagon's by the shoelace formula over a fine outline)
      constexpr auto n = 512;
      for (const auto blades : {0u, 5u, 6u}) {
        const auto shape = ApertureShape(blades, static_cast<Float>(0.2));
        for (const auto line : {-0.6, -0.1, 0.35, 0.7}) {
          auto right = 0;
          for (auto i = 0; i < n; ++i) {
            for (auto j = 0; j < n; ++j) {
              right += static_cast<double>(x(shape.point(cellCenter(i, j, n)))) > line ? 1 : 0;
            }
          }
          // the area right of the line by strips
          constexpr auto strips = 20000;
          auto area = 0.0;
          for (auto strip = 0; strip < strips; ++strip) {
            const auto sx = line + (1.0 - line) * (strip + 0.5) / strips;
            // the chord of the opening at sx
            auto low = 1.0, high = -1.0;
            if (shape.isRound()) {
              high = std::sqrt(std::max(0.0, 1.0 - sx * sx));
              low = -high;
            } else {
              const auto &corners = shape.corners();
              for (size_t edge = 0; edge + 1 < corners.size(); ++edge) {
                const auto x0 = static_cast<double>(x(corners[edge])), y0 = static_cast<double>(y(corners[edge]));
                const auto x1 = static_cast<double>(x(corners[edge + 1]));
                const auto y1 = static_cast<double>(y(corners[edge + 1]));
                if ((x0 - sx) * (x1 - sx) <= 0.0 && x0 != x1) {
                  const auto sy = y0 + (y1 - y0) * (sx - x0) / (x1 - x0);
                  low = std::min(low, sy);
                  high = std::max(high, sy);
                }
              }
            }
            area += std::max(0.0, high - low) * (1.0 - line) / strips;
          }
          Assert::AreEqual(
              area / static_cast<double>(shape.area()), right / static_cast<double>(n * n), 2e-3, L"share",
              LINE_INFO()
          );
        }
      }
    }

    TEST_METHOD(neighbouringNumbersGiveNeighbouringPoints) {
      // no jump anywhere in the square: a step of 1 / n moves the point by a few times as much at most (the angle
      // turns by a quarter turn over a side of the square's ring)
      constexpr auto n = 300;
      const auto step = 1.0 / n;
      for (const auto blades : {0u, 3u, 5u, 6u, 8u}) {
        const auto shape = ApertureShape(blades, static_cast<Float>(0.1));
        for (auto i = 0; i + 1 < n; ++i) {
          for (auto j = 0; j + 1 < n; ++j) {
            const auto here = shape.point(cellCenter(i, j, n));
            Assert::IsTrue(
                static_cast<double>(length(shape.point(cellCenter(i + 1, j, n)) - here)) < 4.0 * step, L"along x",
                LINE_INFO()
            );
            Assert::IsTrue(
                static_cast<double>(length(shape.point(cellCenter(i, j + 1, n)) - here)) < 4.0 * step, L"along y",
                LINE_INFO()
            );
          }
        }
      }
    }
  };
}
