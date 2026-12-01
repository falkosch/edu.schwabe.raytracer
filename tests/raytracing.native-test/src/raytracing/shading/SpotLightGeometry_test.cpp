#include "raytracing_tests.h"

#include <raytracing/shading/SpotLightGeometry.h>

#include <cmath>
#include <numbers>

namespace raytracer::test {
  TEST_CLASS(SpotLightGeometryTest) {
    // A point emitter aimed down (-y), 1 behind a disc shutter of radius 0.5: a cone of 26.6 degrees around the axis
    static SpotLightGeometry pointSpot() {
      SpotLightGeometry value{};
      value.length = 1.0f;
      value.shutterHalfSize = Float4(0.5f, 0.5f, 0.0f, 0.0f);
      return value;
    }

    // The unit direction out of the shutter of pointSpot with the slopes along its tangents (x and z)
    static Float4 direction(const Float slopeU, const Float slopeV) {
      return normalize3(Float4(slopeU, -1.0f, slopeV, 0.0f));
    }

    static Float degrees(const Float value) {
      return value * std::numbers::pi_v<Float> / 180.0f;
    }

  public:
    TEST_METHOD(theFrameIsRightHanded) {
      const auto spot = SpotLightGeometry();
      Assert::AreEqual(0.0f, length3(cross3(spot.tangentU, spot.tangentV) - spot.axis), 1e-6f, L"u x v", LINE_INFO());
      Assert::IsTrue(spot.pointEmitter(), L"a point emitter", LINE_INFO());
    }

    TEST_METHOD(anEmitterWithoutAreaIsAPoint) {
      auto spot = SpotLightGeometry();
      spot.emitterShape = SpotShape::Rectangle;
      spot.emitterHalfSize = Float4(0.1f, 0.0f, 0.0f, 0.0f);
      Assert::IsTrue(spot.pointEmitter(), L"a rectangle with a side 0", LINE_INFO());
      spot.emitterHalfSize = Float4(0.1f, 0.2f, 0.0f, 0.0f);
      Assert::IsFalse(spot.pointEmitter(), L"a rectangle", LINE_INFO());
      Assert::AreEqual(0.08f, spot.emitterArea(), 1e-7f, L"its area", LINE_INFO());
      spot.emitterShape = SpotShape::Disc;
      Assert::AreEqual(std::numbers::pi_v<Float> * 0.01f, spot.emitterArea(), 1e-7f, L"a disc's area", LINE_INFO());
    }

    TEST_METHOD(emitterLiesItsLengthBehindTheShutter) {
      const auto spot = pointSpot();
      Assert::AreEqual(0.0f, length3(spot.emitterOffset() - Float4(0.0f, 1.0f, 0.0f, 0.0f)), 1e-6f, L"offset",
                       LINE_INFO());
    }

    TEST_METHOD(pointEmitterLightsItsConeByTheCosineToTheAxis) {
      const auto spot = pointSpot();
      // the point 2 below the shutter, 3 below the emitter
      const auto at = [&spot](const Float angle) {
        return spot.pointEmitterFactor(Float4(3.0f * std::tan(degrees(angle)), -2.0f, 0.0f, 0.0f));
      };
      Assert::AreEqual(1.0f, at(0.0f), 1e-6f, L"on the axis", LINE_INFO());
      Assert::AreEqual(std::cos(degrees(20.0f)), at(20.0f), 1e-6f, L"inside the cone", LINE_INFO());
      Assert::AreEqual(std::cos(degrees(26.0f)), at(26.0f), 1e-6f, L"at its edge", LINE_INFO());
      Assert::AreEqual(0.0f, at(27.0f), 1e-6f, L"outside", LINE_INFO());
      Assert::AreEqual(0.0f, spot.pointEmitterFactor(Float4(0.0f, 0.5f, 0.0f, 0.0f)), 1e-6f, L"behind the shutter",
                       LINE_INFO());
    }

    TEST_METHOD(pointEmitterBehindARectangleShutterLightsAPyramid) {
      auto spot = pointSpot();
      spot.shutterShape = SpotShape::Rectangle;
      spot.shutterHalfSize = Float4(0.5f, 0.25f, 0.0f, 0.0f);
      // slopes up to 0.5 along u and 0.25 along v; the corner's direction passes, beyond either side doesn't
      Assert::IsTrue(spot.pointEmitterFactor(Float4(0.45f * 3.0f, -2.0f, 0.2f * 3.0f, 0.0f)) > 0.0f, L"the corner",
                     LINE_INFO());
      Assert::AreEqual(0.0f, spot.pointEmitterFactor(Float4(0.0f, -2.0f, 0.3f * 3.0f, 0.0f)), 1e-6f, L"beyond v",
                       LINE_INFO());
      Assert::AreEqual(0.0f, spot.pointEmitterFactor(Float4(0.55f * 3.0f, -2.0f, 0.0f, 0.0f)), 1e-6f, L"beyond u",
                       LINE_INFO());
      spot.shutterHalfSize = Float4(0.5f, 0.0f, 0.0f, 0.0f);
      Assert::AreEqual(0.0f, spot.pointEmitterFactor(Float4(0.0f, -2.0f, 0.0f, 0.0f)), 1e-6f, L"a closed shutter",
                       LINE_INFO());
    }

    TEST_METHOD(honeycombPassesLessTowardsItsCutoff) {
      auto spot = pointSpot();
      const auto cutoff = std::tan(degrees(30.0f));
      spot.honeycombSlope = 1.0f / cutoff;
      Assert::AreEqual(1.0f, spot.transmission(direction(0.0f, 0.0f)), 1e-6f, L"along the axis", LINE_INFO());
      Assert::AreEqual(0.5f, spot.transmission(direction(0.5f * cutoff, 0.0f)), 1e-6f, L"half way along u",
                       LINE_INFO());
      Assert::AreEqual(0.25f, spot.transmission(direction(0.5f * cutoff, -0.5f * cutoff)), 1e-6f,
                       L"half way along both", LINE_INFO());
      Assert::AreEqual(0.0f, spot.transmission(direction(0.0f, 1.1f * cutoff)), 1e-6f, L"beyond the cutoff",
                       LINE_INFO());
      Assert::AreEqual(0.0f, spot.transmission(Float4(0.0f, 1.0f, 0.0f, 0.0f)), 1e-6f, L"backwards", LINE_INFO());
    }

    TEST_METHOD(withoutHoneycombEveryDirectionOutOfTheShutterPasses) {
      const auto spot = pointSpot();
      Assert::AreEqual(1.0f, spot.transmission(direction(3.0f, -2.0f)), 1e-6f, L"far off the axis", LINE_INFO());
      Assert::AreEqual(0.0f, spot.transmission(Float4(1.0f, 0.1f, 0.0f, 0.0f)), 1e-6f, L"backwards", LINE_INFO());
    }

    TEST_METHOD(transmissionInLanesIsTheTransmissionOfEachDirection) {
      auto spot = pointSpot();
      spot.honeycombSlope = 1.5f;
      Float3 directions[Float3x8::SIZE_SOA];
      for (ASizeT lane = 0; lane < Float3x8::SIZE_SOA; ++lane) {
        const auto slope = 0.1f * static_cast<Float>(lane) - 0.3f;
        directions[lane] = convert<Float3>(direction(slope, 0.5f * slope));
      }
      directions[7] = Float3(0.0f, 1.0f, 0.0f);
      alignas(YMM_ALIGNMENT) Float transmissions[Float3x8::SIZE_SOA];
      store(spot.transmission(Float3x8(directions)), transmissions);
      for (ASizeT lane = 0; lane < Float3x8::SIZE_SOA; ++lane) {
        Assert::AreEqual(spot.transmission(convert<Float4>(directions[lane])), transmissions[lane], 1e-6f,
                         L"lane", LINE_INFO());
      }
    }
  };
}
