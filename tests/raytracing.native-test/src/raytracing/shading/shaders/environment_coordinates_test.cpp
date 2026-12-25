#include "raytracing_tests.h"

#include <raytracing/shading/shaders/environment_coordinates.h>

#include <cmath>
#include <string>

namespace raytracer::test {
  TEST_CLASS(EnvironmentCoordinatesTest) {
    static constexpr auto Tolerance = static_cast<Float>(1e-5);

    static void assertCoordinates(
        const EnvironmentProjection projection, const Float4 &direction, const Float u, const Float v,
        const wchar_t *message
    ) {
      const auto coordinates = environmentCoordinates(projection, normalize3(direction));
      Assert::AreEqual(u, x(coordinates), Tolerance, (std::wstring(message) + L": u").c_str(), LINE_INFO());
      Assert::AreEqual(v, y(coordinates), Tolerance, (std::wstring(message) + L": v").c_str(), LINE_INFO());
    }

    static Float radiusFromCenter(const Float4 &coordinates) {
      return std::sqrt(sqr(x(coordinates) - Half<Float>()) + sqr(y(coordinates) - Half<Float>()));
    }

  public:
    TEST_METHOD(fisheyeDomeUsesXAndZ) {
      constexpr auto dome = EnvironmentProjection::FisheyeDome;
      assertCoordinates(dome, OneY<Float4>(), Half<Float>(), Half<Float>(), L"zenith in the center");
      assertCoordinates(dome, OneX<Float4>(), One<Float>(), Half<Float>(), L"+x on the horizon");
      assertCoordinates(
          dome, Float4{Zero<Float>(), Zero<Float>(), NegativeOne<Float>(), Zero<Float>()}, Half<Float>(), Zero<Float>(),
          L"-z on the horizon"
      );
      assertCoordinates(
          dome, Float4{Zero<Float>(), NegativeOne<Float>(), Zero<Float>(), Zero<Float>()}, Half<Float>(), Half<Float>(),
          L"nadir mirrors the zenith"
      );
    }

    TEST_METHOD(mirrorBallCenterIsTheViewDirection) {
      constexpr auto ball = EnvironmentProjection::MirrorBall;
      const auto sine45 = Half<Float>() * std::sqrt(Half<Float>());
      assertCoordinates(
          ball, Float4{Zero<Float>(), Zero<Float>(), NegativeOne<Float>(), Zero<Float>()}, Half<Float>(), Half<Float>(),
          L"-z in the center"
      );
      // a side direction is 90 degrees off: sin(45 degrees) of the ball's radius 0.5
      assertCoordinates(ball, OneY<Float4>(), Half<Float>(), Half<Float>() + sine45, L"up above the center");
      assertCoordinates(
          ball, Float4{Zero<Float>(), NegativeOne<Float>(), Zero<Float>(), Zero<Float>()}, Half<Float>(),
          Half<Float>() - sine45, L"down below the center"
      );
      assertCoordinates(ball, OneX<Float4>(), Half<Float>() - sine45, Half<Float>(), L"+x mirrored to the left");
    }

    TEST_METHOD(mirrorBallRimIsBehindTheCamera) {
      const auto nearlyBack = environmentCoordinates(
          EnvironmentProjection::MirrorBall,
          normalize3(Float4{static_cast<Float>(1e-3), Zero<Float>(), One<Float>(), Zero<Float>()})
      );
      Assert::AreEqual(
          Half<Float>(), radiusFromCenter(nearlyBack), static_cast<Float>(1e-3), L"+z on the rim", LINE_INFO()
      );
      for (int i = 0; i < 100; ++i) {
        const auto angle = static_cast<Float>(0.0628) * static_cast<Float>(i);
        const Float4 direction{
            std::cos(angle) * static_cast<Float>(0.6), std::sin(angle) * static_cast<Float>(0.6),
            (i % 2 ? static_cast<Float>(0.8) : static_cast<Float>(-0.8)), Zero<Float>()
        };
        const auto coordinates = environmentCoordinates(EnvironmentProjection::MirrorBall, direction);
        Assert::IsTrue(radiusFromCenter(coordinates) <= Half<Float>() + Tolerance, L"inside the ball", LINE_INFO());
      }
    }

    TEST_METHOD(angularMapRadiusIsLinearInTheAngle) {
      constexpr auto map = EnvironmentProjection::AngularMap;
      assertCoordinates(
          map, Float4{Zero<Float>(), Zero<Float>(), NegativeOne<Float>(), Zero<Float>()}, Half<Float>(), Half<Float>(),
          L"-z in the center"
      );
      assertCoordinates(map, OneY<Float4>(), Half<Float>(), static_cast<Float>(0.75), L"up at half the radius");
      assertCoordinates(
          map, Float4{Zero<Float>(), NegativeOne<Float>(), Zero<Float>(), Zero<Float>()}, Half<Float>(),
          static_cast<Float>(0.25), L"down at half the radius"
      );
      assertCoordinates(map, OneX<Float4>(), static_cast<Float>(0.25), Half<Float>(), L"+x mirrored to the left");
      // 45 degrees up from -z: a quarter of the half radius
      assertCoordinates(
          map, Float4{Zero<Float>(), One<Float>(), NegativeOne<Float>(), Zero<Float>()}, Half<Float>(),
          static_cast<Float>(0.625), L"45 degrees up"
      );
      const auto nearlyBack = environmentCoordinates(
          map, normalize3(Float4{Zero<Float>(), static_cast<Float>(1e-3), One<Float>(), Zero<Float>()})
      );
      Assert::AreEqual(
          Half<Float>(), radiusFromCenter(nearlyBack), static_cast<Float>(1e-3), L"+z on the rim", LINE_INFO()
      );
    }

    TEST_METHOD(latitudeLongitudeCoversAzimuthAndElevation) {
      constexpr auto map = EnvironmentProjection::LatitudeLongitude;
      assertCoordinates(
          map, Float4{Zero<Float>(), Zero<Float>(), NegativeOne<Float>(), Zero<Float>()}, Half<Float>(), Half<Float>(),
          L"-z in the center"
      );
      assertCoordinates(map, OneX<Float4>(), static_cast<Float>(0.75), Half<Float>(), L"+x to the right");
      assertCoordinates(
          map, Float4{NegativeOne<Float>(), Zero<Float>(), Zero<Float>(), Zero<Float>()}, static_cast<Float>(0.25),
          Half<Float>(), L"-x to the left"
      );
      // the poles have no azimuth: any u is right
      Assert::AreEqual(One<Float>(), y(environmentCoordinates(map, OneY<Float4>())), Tolerance,
                       L"zenith on the top row", LINE_INFO());
      Assert::AreEqual(
          Zero<Float>(),
          y(environmentCoordinates(map, Float4{Zero<Float>(), NegativeOne<Float>(), Zero<Float>(), Zero<Float>()})),
          Tolerance, L"nadir on the bottom row", LINE_INFO()
      );
      assertCoordinates(
          map, Float4{One<Float>(), One<Float>(), Zero<Float>(), Zero<Float>()}, static_cast<Float>(0.75),
          static_cast<Float>(0.75), L"45 degrees up"
      );
    }

    TEST_METHOD(latitudeLongitudeSeamIsBehindTheCamera) {
      const auto right = environmentCoordinates(
          EnvironmentProjection::LatitudeLongitude,
          normalize3(Float4{static_cast<Float>(1e-3), Zero<Float>(), One<Float>(), Zero<Float>()})
      );
      const auto left = environmentCoordinates(
          EnvironmentProjection::LatitudeLongitude,
          normalize3(Float4{static_cast<Float>(-1e-3), Zero<Float>(), One<Float>(), Zero<Float>()})
      );
      Assert::AreEqual(One<Float>(), x(right), static_cast<Float>(1e-3), L"right of the seam at u = 1", LINE_INFO());
      Assert::AreEqual(Zero<Float>(), x(left), static_cast<Float>(1e-3), L"left of the seam at u = 0", LINE_INFO());
    }

    TEST_METHOD(allSkyFisheyeRadiusIsLinearInTheAngleToTheZenith) {
      constexpr auto horizon = static_cast<Float>(0.4);
      const auto at = [](const Float4 &direction) {
        return environmentCoordinates(EnvironmentProjection::AllSkyFisheye, normalize3(direction), horizon);
      };
      const auto assertAt = [&](const Float4 &direction, const Float u, const Float v, const wchar_t *message) {
        const auto coordinates = at(direction);
        Assert::AreEqual(u, x(coordinates), Tolerance, (std::wstring(message) + L": u").c_str(), LINE_INFO());
        Assert::AreEqual(v, y(coordinates), Tolerance, (std::wstring(message) + L": v").c_str(), LINE_INFO());
      };
      assertAt(OneY<Float4>(), Half<Float>(), Half<Float>(), L"zenith in the center");
      assertAt(OneX<Float4>(), Half<Float>() + horizon, Half<Float>(), L"+x on the horizon, to the right");
      assertAt(
          Float4{Zero<Float>(), Zero<Float>(), NegativeOne<Float>(), Zero<Float>()}, Half<Float>(),
          Half<Float>() - horizon, L"-z on the horizon, at the bottom"
      );
      assertAt(
          Float4{One<Float>(), One<Float>(), Zero<Float>(), Zero<Float>()}, Half<Float>() + Half<Float>() * horizon,
          Half<Float>(), L"45 degrees up: half the radius"
      );
      // 30 degrees below the horizon: 120 of 90 degrees from the zenith, beyond the horizon
      assertAt(
          Float4{
              std::cos(static_cast<Float>(0.5236)), -std::sin(static_cast<Float>(0.5236)), Zero<Float>(), Zero<Float>()
          },
          Half<Float>() + horizon * static_cast<Float>(4) / static_cast<Float>(3), Half<Float>(), L"below the horizon"
      );
      assertAt(
          Float4{Zero<Float>(), NegativeOne<Float>(), Zero<Float>(), Zero<Float>()}, Half<Float>(),
          Half<Float>() - Two<Float>() * horizon, L"nadir as -z, twice the radius"
      );
    }

    // The footprint of a cone against the coordinates of the directions around its rim: they lie on its ellipse, but
    // where a projection pulls directions apart (shown below by the sine of the angle to there)
    TEST_METHOD(footprintsHoldTheDirectionsAroundACone) {
      constexpr auto spread = 0.004;
      constexpr auto horizon = static_cast<Float>(0.43);
      const auto vector = [](const double x, const double y, const double z) {
        return Float4(static_cast<Float>(x), static_cast<Float>(y), static_cast<Float>(z), Zero<Float>());
      };
      for (const auto projection :
           {EnvironmentProjection::FisheyeDome, EnvironmentProjection::AllSkyFisheye, EnvironmentProjection::MirrorBall,
            EnvironmentProjection::AngularMap, EnvironmentProjection::LatitudeLongitude}) {
        for (auto i = 0; i < 200; ++i) {
          // even over the sphere, but near the vertical and the horizon and the back of the discs
          const auto height = -0.95 + 1.9 * (i + 0.5) / 200.0;
          const auto across = std::sqrt(1.0 - height * height);
          const auto direction = vector(across * std::sin(2.4 * i), height, -across * std::cos(2.4 * i));
          if (std::abs(height) < 0.1 || z(direction) > static_cast<Float>(0.9)) {
            continue;
          }
          const auto footprint = environmentFootprint(projection, direction, static_cast<Float>(spread), horizon);
          const auto center = environmentCoordinates(projection, direction, horizon);
          // the point p of the plane as a + b of its diameters' halves: a^2 + b^2 = 1 on the ellipse
          const auto u1 = 0.5 * x(footprint), v1 = 0.5 * y(footprint), u2 = 0.5 * z(footprint), v2 = 0.5 * w(footprint);
          const auto determinant = u1 * v2 - u2 * v1;
          const auto first = normalize3(cross3(direction, vector(0.3, 0.2, 0.9)));
          const auto second = cross3(direction, first);
          for (auto k = 0; k < 8; ++k) {
            const auto turn = 0.785398 * k;
            const auto rim = normalize3(
                direction + first * Float4(static_cast<Float>(0.5 * spread * std::cos(turn)))
                + second * Float4(static_cast<Float>(0.5 * spread * std::sin(turn)))
            );
            const auto off = environmentCoordinates(projection, rim, horizon) - center;
            const auto du = static_cast<double>(x(off));
            const auto dv = static_cast<double>(y(off));
            if (std::abs(du) > 0.5) {
              continue;  // the seam of a map
            }
            const auto a = (du * v2 - dv * u2) / determinant;
            const auto b = (dv * u1 - du * v1) / determinant;
            Assert::AreEqual(
                1.0, std::hypot(a, b), 0.05,
                (L"projection " + std::to_wstring(static_cast<int>(projection)) + L", direction " + std::to_wstring(i))
                    .c_str(),
                LINE_INFO()
            );
          }
        }
      }
    }

    // At the poles and rims the footprint stays within the image's reach
    TEST_METHOD(footprintsStayBoundedWhereAProjectionPullsDirectionsApart) {
      constexpr auto spread = static_cast<Float>(0.004);
      for (const auto projection :
           {EnvironmentProjection::FisheyeDome, EnvironmentProjection::AllSkyFisheye, EnvironmentProjection::MirrorBall,
            EnvironmentProjection::AngularMap, EnvironmentProjection::LatitudeLongitude}) {
        for (const auto &direction :
             {OneX<Float4>(), -OneX<Float4>(), OneY<Float4>(), -OneY<Float4>(), OneZ<Float4>(), -OneZ<Float4>()}) {
          const auto footprint = abs(environmentFootprint(projection, direction, spread));
          Assert::IsTrue(allTrue(footprint < Float4(static_cast<Float>(0.1))), L"bounded", LINE_INFO());
        }
      }
    }
  };
}
