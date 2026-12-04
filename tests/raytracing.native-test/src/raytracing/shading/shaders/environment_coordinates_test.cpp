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
  };
}
