#include "raytracing_tests.h"

#include <raytracing/common/HDRImage.h>
#include <raytracing/shading/SpotGobo.h>
#include <raytracing/shading/SpotLightGeometry.h>

#include <cmath>
#include <memory>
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

    // A gobo of 2 x 2 texels: the left column of one colour, the right one of another (black and white)
    static std::shared_ptr<const SpotGobo> halfGobo(const Float4 &left = Zero<Float4>(),
                                                    const Float4 &right = One<Float4>()) {
      auto image = std::make_unique<HDRImage>(Size2(2, 2));
      (*image)[0] = left;
      (*image)[1] = right;
      (*image)[2] = left;
      (*image)[3] = right;
      return std::make_shared<const SpotGobo>(std::move(image));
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

    TEST_METHOD(frameCoordinatesRunAlongTheTangentsAndTheAxis) {
      const auto spot = pointSpot();
      const auto coordinates = spot.frameCoordinates(Float4(0.3f, -2.0f, 0.4f, 1.0f));
      Assert::AreEqual(0.3f, x(coordinates), 1e-6f, L"along u (x)", LINE_INFO());
      Assert::AreEqual(0.4f, y(coordinates), 1e-6f, L"along v (z)", LINE_INFO());
      Assert::AreEqual(2.0f, z(coordinates), 1e-6f, L"along the axis (down)", LINE_INFO());
      Assert::AreEqual(0.0f, w(coordinates), L"w", LINE_INFO());
    }

    TEST_METHOD(outlinesHoldTheirPoints) {
      auto spot = pointSpot();
      Assert::IsTrue(spot.withinShutter(Float4(0.3f, 0.39f, 7.0f, 0.0f), 0.0f), L"inside the disc", LINE_INFO());
      Assert::IsFalse(spot.withinShutter(Float4(0.3f, 0.41f, 0.0f, 0.0f), 0.0f), L"outside it", LINE_INFO());
      Assert::IsTrue(spot.withinShutter(Float4(0.3f, 0.41f, 0.0f, 0.0f), 0.02f), L"within the margin", LINE_INFO());
      spot.shutterShape = SpotShape::Rectangle;
      spot.shutterHalfSize = Float4(0.5f, 0.25f, 0.0f, 0.0f);
      Assert::IsTrue(spot.withinShutter(Float4(-0.45f, 0.24f, 0.0f, 0.0f), 0.0f), L"inside the rectangle", LINE_INFO());
      Assert::IsFalse(spot.withinShutter(Float4(0.1f, -0.26f, 0.0f, 0.0f), 0.0f), L"beyond v", LINE_INFO());
      spot.emitterHalfSize = Float4(0.2f, 0.2f, 0.0f, 0.0f);
      Assert::IsTrue(spot.withinEmitter(Float4(0.1f, 0.1f, 0.0f, 0.0f)), L"inside the emitter's disc", LINE_INFO());
      Assert::IsFalse(spot.withinEmitter(Float4(0.2f, 0.1f, 0.0f, 0.0f)), L"outside it", LINE_INFO());
    }

    TEST_METHOD(theOpeningShowsTheEmitterBehindIt) {
      // a disc emitter of radius 0.2 1 above the shutter, the spot aimed down: rays up into the opening
      auto spot = pointSpot();
      spot.emitterHalfSize = Float4(0.2f, 0.2f, 0.0f, 0.0f);
      const auto atCenter = [&spot](const Float4 &direction) {
        return spot.openingView(Zero<Float4>(), direction, -direction * 10.0f).factor;
      };
      Assert::AreEqual(1.0f, atCenter(OneY<Float4>()), 1e-6f, L"along the axis", LINE_INFO());
      Assert::AreEqual(1.0f, atCenter(normalize3(Float4(0.15f, 1.0f, 0.0f, 0.0f))), 1e-6f, L"the emitter's side",
                       LINE_INFO());
      Assert::AreEqual(0.0f, atCenter(normalize3(Float4(0.25f, 1.0f, 0.0f, 0.0f))), 1e-6f, L"the black hull",
                       LINE_INFO());
      Assert::AreEqual(0.0f, atCenter(-OneY<Float4>()), 1e-6f, L"from behind the shutter", LINE_INFO());
      // from the opening's rim, the direction towards the emitter's center
      Assert::AreEqual(1.0f,
                       spot.openingView(Float4(0.4f, 0.0f, 0.0f, 0.0f), Float4(-0.4f, 1.0f, 0.0f, 0.0f),
                                          Float4(4.4f, -10.0f, 0.0f, 0.0f)).factor,
                       1e-6f, L"a direction of any length", LINE_INFO());

      spot.honeycombSlope = 2.0f;
      Assert::AreEqual(spot.transmission(normalize3(Float4(-0.15f, -1.0f, 0.0f, 0.0f))),
                       atCenter(normalize3(Float4(0.15f, 1.0f, 0.0f, 0.0f))), 1e-6f, L"the honeycomb's transmission",
                       LINE_INFO());

      spot.emitterShape = SpotShape::Rectangle;
      spot.emitterHalfSize = Float4(0.2f, 0.1f, 0.0f, 0.0f);
      spot.honeycombSlope = 0.0f;
      Assert::AreEqual(1.0f, atCenter(Float4(0.15f, 1.0f, 0.05f, 0.0f)), 1e-6f, L"inside the rectangle", LINE_INFO());
      Assert::AreEqual(0.0f, atCenter(Float4(0.15f, 1.0f, 0.15f, 0.0f)), 1e-6f, L"beyond v", LINE_INFO());

      Assert::AreEqual(0.0f, pointSpot().openingView(Zero<Float4>(), OneY<Float4>(), -OneY<Float4>()).factor,
                       L"a point emitter: no radiance", LINE_INFO());
    }

    TEST_METHOD(aLensBendsTheRaysIntoTheHullTowardsTheAxis) {
      // a disc emitter of radius 0.2 1 above the shutter, a lens of focal length 0.5: a ray parallel to the axis at
      // the offset 0.3 crosses the axis 0.5 into the hull and meets the emitter at -0.3; at 0.5 it meets it at -0.5
      auto spot = pointSpot();
      spot.emitterHalfSize = Float4(0.2f, 0.2f, 0.0f, 0.0f);
      spot.lensPower = 2.0f;
      const auto up = OneY<Float4>();
      Assert::AreEqual(1.0f, spot.openingView(Float4(0.15f, 0.0f, 0.0f, 0.0f), up, -up).factor, 1e-6f, L"near the axis",
                       LINE_INFO());
      Assert::AreEqual(0.0f, spot.openingView(Float4(0.45f, 0.0f, 0.0f, 0.0f), up, -up).factor, 1e-6f,
                       L"beyond the emitter's image", LINE_INFO());
      // without the lens, the same ray at 0.15 meets the emitter at 0.15, at 0.25 the hull
      spot.lensPower = 0.0f;
      Assert::AreEqual(0.0f, spot.openingView(Float4(0.25f, 0.0f, 0.0f, 0.0f), up, -up).factor, 1e-6f, L"no lens",
                       LINE_INFO());
    }

    TEST_METHOD(barnDoorsBlockTheRaysTheyHide) {
      auto spot = pointSpot();
      spot.emitterHalfSize = Float4(0.4f, 0.4f, 0.0f, 0.0f);
      spot.barnDoorHalfSize = Float4(0.5f, 0.1f, 0.0f, 0.0f);
      spot.barnDoorDistance = 0.5f;
      const auto direction = normalize3(Float4(0.0f, 1.0f, 0.15f, 0.0f));
      // from 1 below the shutter, the ray crosses the opening's plane at 0.075 along v: inside; along u at 0.15 too
      Assert::AreEqual(1.0f, spot.openingView(Zero<Float4>(), direction, Float4(0.0f, -1.0f, -0.15f, 0.0f)).factor,
                       1e-6f, L"through the opening", LINE_INFO());
      const auto steep = normalize3(Float4(0.0f, 1.0f, 0.3f, 0.0f));
      Assert::AreEqual(0.0f, spot.openingView(Zero<Float4>(), steep, Float4(0.0f, -1.0f, -0.3f, 0.0f)).factor, 1e-6f,
                       L"hidden by a flap", LINE_INFO());
      // a ray from between the flaps
      Assert::AreEqual(1.0f, spot.openingView(Zero<Float4>(), steep, Float4(0.0f, -0.2f, -0.06f, 0.0f)).factor, 1e-6f,
                       L"from between the flaps", LINE_INFO());
      // 0.3 in front of the shutter the flaps reach 0.26 along v
      Assert::IsTrue(spot.betweenBarnDoors(Float4(0.0f, 0.25f, 0.3f, 0.0f)), L"between the flaps", LINE_INFO());
      Assert::IsFalse(spot.betweenBarnDoors(Float4(0.0f, 0.27f, 0.3f, 0.0f)), L"beside them", LINE_INFO());
    }

    TEST_METHOD(aTiltedShuttersFrameTurnsAboutItsSides) {
      auto spot = pointSpot();
      spot.shutterTilt = Float4(std::cos(0.3f), std::sin(0.3f), std::cos(0.2f), std::sin(0.2f));
      Assert::IsTrue(spot.tilted(), L"tilted", LINE_INFO());
      Assert::IsTrue(spot.extended(), L"beyond the lanes", LINE_INFO());
      const auto u = spot.shutterTangentU();
      const auto v = spot.shutterTangentV();
      const auto normal = spot.shutterNormal();
      Assert::AreEqual(0.0f, length3(cross3(u, v) - normal), 1e-6f, L"u x v", LINE_INFO());
      Assert::AreEqual(std::cos(0.3f) * std::cos(0.2f), dot3(normal, spot.axis), 1e-6f, L"its normal's cosine",
                       LINE_INFO());
      Assert::IsFalse(SpotLightGeometry().tilted(), L"untilted", LINE_INFO());
      Assert::IsFalse(SpotLightGeometry().extended(), L"plain", LINE_INFO());
    }

    TEST_METHOD(aPlainPointEmittersIncidenceIsItsConesFactorOverTheSquaredDistance) {
      const auto spot = pointSpot();
      const auto point = Float4(0.3f, -2.0f, 0.2f, 0.0f);
      const auto incidence = spot.pointEmitterIncidence(point);
      const auto toEmitter = spot.emitterOffset() - point;
      Assert::AreEqual(spot.pointEmitterFactor(point) / dot3(toEmitter, toEmitter), incidence.factor, 1e-6f,
                       L"the factor", LINE_INFO());
      Assert::AreEqual(0.0f, length3(incidence.direction - normalize3(toEmitter)), 1e-6f, L"towards the emitter",
                       LINE_INFO());
      // its shadow ray ends at the shutter, 2 of the 3 along the axis
      Assert::AreEqual(length3(toEmitter) * 2.0f / 3.0f, incidence.shadowDistance, 1e-5f, L"at the shutter",
                       LINE_INFO());
    }

    TEST_METHOD(aGreyscaleGoboLetsItsImagesValuesPass) {
      // in the shutter's plane, spanning its bounding square (radius 0.5): u -0.3 black, 0.3 white, beyond 0.5 opaque
      auto spot = pointSpot();
      spot.gobo = halfGobo();
      spot.goboPlane = SpotGoboPlane::Shutter;
      Assert::IsTrue(spot.extended(), L"beyond the lanes", LINE_INFO());
      Assert::AreEqual(0.0f, spot.goboTransmission(Float4(-0.3f, 0.1f, 0.0f, 0.0f)).peak, 1e-6f, L"black", LINE_INFO());
      Assert::AreEqual(1.0f, spot.goboTransmission(Float4(0.3f, 0.1f, 0.0f, 0.0f)).peak, 1e-6f, L"white", LINE_INFO());
      Assert::AreEqual(0.0f, spot.goboTransmission(Float4(0.6f, 0.0f, 0.0f, 0.0f)).peak, 1e-6f, L"beyond it",
                       LINE_INFO());
      spot.goboTurn = Float4(-1.0f, 0.0f, 0.0f, 0.0f);
      Assert::AreEqual(1.0f, spot.goboTransmission(Float4(-0.3f, 0.1f, 0.0f, 0.0f)).peak, 1e-6f, L"turned half way",
                       LINE_INFO());
      spot.goboTurn = Float4(1.0f, 0.0f, 0.0f, 0.0f);

      // the point emitter casts it: from 2 below the shutter (3 below the emitter) the line crosses at a third of the
      // offset
      Assert::AreEqual(0.0f, spot.pointEmitterIncidence(Float4(-0.9f, -2.0f, 0.0f, 0.0f)).factor, 1e-6f,
                       L"its shadow", LINE_INFO());
      Assert::IsTrue(spot.pointEmitterIncidence(Float4(0.9f, -2.0f, 0.0f, 0.0f)).factor > 0.0f, L"its light",
                     LINE_INFO());
      Assert::AreEqual(1.0f, SpotLightGeometry().goboTransmission(Float4(5.0f, 0.0f, 0.0f, 0.0f)).peak, L"no gobo",
                       LINE_INFO());
    }

    TEST_METHOD(aColouredGoboColoursTheLightItLetsPass) {
      // the left half red, the right one a dim blue-green, without a channel beyond 1
      auto spot = pointSpot();
      spot.goboPlane = SpotGoboPlane::Shutter;
      spot.gobo = halfGobo();
      Assert::IsFalse(spot.hasColoredGobo(), L"black and white", LINE_INFO());
      Assert::AreEqual(0.0f, length3(spot.goboTransmission(Float4(0.3f, 0.0f, 0.0f, 0.0f)).color - Float4(1, 1, 1, 0)),
                       0.0f, L"no colour", LINE_INFO());
      spot.gobo = halfGobo(Float4(3.0f, 0.25f, 0.0f, 0.0f), Float4(0.0f, 0.2f, 0.4f, 0.0f));
      Assert::IsTrue(spot.hasColoredGobo(), L"red and blue-green", LINE_INFO());
      const auto red = spot.goboTransmission(Float4(-0.3f, 0.1f, 0.0f, 0.0f));
      Assert::AreEqual(1.0f, red.peak, 1e-6f, L"all of the red", LINE_INFO());
      Assert::AreEqual(0.0f, length3(red.color - Float4(1.0f, 0.25f, 0.0f, 0.0f)), 1e-6f, L"red", LINE_INFO());
      const auto blue = spot.goboTransmission(Float4(0.3f, 0.1f, 0.0f, 0.0f));
      Assert::AreEqual(0.4f, blue.peak, 1e-6f, L"its blue", LINE_INFO());
      Assert::AreEqual(0.0f, length3(blue.color - Float4(0.0f, 0.5f, 1.0f, 0.0f)), 1e-6f, L"per its blue", LINE_INFO());
      const auto beyond = spot.goboTransmission(Float4(0.6f, 0.0f, 0.0f, 0.0f));
      Assert::AreEqual(0.0f, beyond.peak, 0.0f, L"opaque beyond it", LINE_INFO());

      // the point emitter's light takes the colour where it crosses
      const auto incidence = spot.pointEmitterIncidence(Float4(0.9f, -2.0f, 0.0f, 0.0f));
      Assert::AreEqual(0.0f, length3(incidence.goboColor - Float4(0.0f, 0.5f, 1.0f, 0.0f)), 1e-6f, L"on the point",
                       LINE_INFO());
      Assert::IsTrue(incidence.factor > 0.0f, L"lit", LINE_INFO());
    }

    TEST_METHOD(aPointEmittersLightThroughATiltedLensKeepsItsFlux) {
      // the lens tilted by 25 and -15 degrees, a point emitter 1 behind its center: the light through a small square of
      // the lens, its flux the emitter's intensity (the cosine to the axis) over the square's solid angle, arrives on
      // the parallelogram where the square's corners' bent rays reach a plane parallel to the lens
      auto spot = pointSpot();
      spot.shutterTilt = Float4(std::cos(degrees(25.0f)), std::sin(degrees(25.0f)), std::cos(degrees(-15.0f)),
                                std::sin(degrees(-15.0f)));
      const auto normal = spot.shutterNormal();
      const auto u = spot.shutterTangentU();
      const auto v = spot.shutterTangentV();
      const auto emitter = spot.emitterOffset();
      for (const auto power : {0.0f, 0.8f, 1.6f, 2.5f}) {
        spot.lensPower = power;
        for (const auto height : {0.7f, 3.0f}) {
          // where the light through the lens's point at (s, t) arrives
          const auto arrival = [&](const Float s, const Float t) {
            const auto onLens = u * s + v * t;
            const auto in = onLens - emitter;
            const auto out = in / dot3(in, normal) - onLens * power;
            return onLens + out * height;
          };
          const auto s = 0.21f;
          const auto t = -0.13f;
          const auto point = arrival(s, t);
          const auto step = 0.01f;
          const auto alongS = (arrival(s + step, t) - arrival(s - step, t)) / (2.0f * step);
          const auto alongT = (arrival(s, t + step) - arrival(s, t - step)) / (2.0f * step);
          const auto spread = length3(cross3(alongS, alongT));
          const auto in = u * s + v * t - emitter;
          const auto distance = length3(in);
          const auto flux = dot3(in, spot.axis) / distance * dot3(in, normal) / distance / sqr(distance);
          const auto incidence = spot.pointEmitterIncidence(point);
          Assert::AreEqual(flux / spread, incidence.factor * -dot3(incidence.direction, normal), 2e-3f * flux / spread,
                           L"the flux per area", LINE_INFO());
          Assert::AreEqual(0.0f, length3(cross3(incidence.direction, point - (u * s + v * t))) / length3(point), 2e-4f,
                           L"from the lens's point", LINE_INFO());
        }
      }
    }

    TEST_METHOD(aGoboInTheGateShowsWhereTheRayMeetsTheEmitter) {
      // a disc emitter of radius 0.2 (the gobo's square: texture u 0.5 + u / 0.4), 1 above the shutter
      auto spot = pointSpot();
      spot.emitterHalfSize = Float4(0.2f, 0.2f, 0.0f, 0.0f);
      spot.gobo = halfGobo();
      const auto up = OneY<Float4>();
      Assert::AreEqual(1.0f, spot.goboAlong(Float4(0.1f, 0.0f, 0.0f, 0.0f), up).peak, 1e-6f, L"white at 0.1",
                       LINE_INFO());
      Assert::AreEqual(0.0f, spot.goboAlong(Float4(-0.1f, 0.0f, 0.0f, 0.0f), up).peak, 1e-6f, L"black at -0.1",
                       LINE_INFO());
      Assert::AreEqual(1.0f, spot.openingView(Float4(0.1f, 0.0f, 0.0f, 0.0f), up, -up).factor, 1e-6f, L"the opening",
                       LINE_INFO());
      Assert::AreEqual(0.0f, spot.openingView(Float4(-0.1f, 0.0f, 0.0f, 0.0f), up, -up).factor, 1e-6f,
                       L"the opening's shadow", LINE_INFO());
      // a lens of focal length 0.5 bends the ray at 0.1 to -0.1 at the emitter
      spot.lensPower = 2.0f;
      Assert::AreEqual(0.0f, spot.goboAlong(Float4(0.1f, 0.0f, 0.0f, 0.0f), up).peak, 1e-6f, L"through the lens",
                       LINE_INFO());
      Assert::AreEqual(0.0f, spot.goboAlong(Float4(0.1f, 0.0f, 0.0f, 0.0f), -up).peak, 1e-6f, L"out of the hull",
                       LINE_INFO());
    }

    TEST_METHOD(aPointEmitterInTheLensesFocusLightsAParallelBeam) {
      // focal length 1: the emitter in the focus, a beam of the shutter's cross section (radius 0.5) whose flux per area
      // stays the emitter's intensity per the squared length
      auto spot = pointSpot();
      spot.lensPower = 1.0f;
      const auto onAxis = [&spot](const Float distance, const Float offset) {
        return spot.pointEmitterIncidence(Float4(offset, -distance, 0.0f, 0.0f));
      };
      for (const auto distance : {0.5f, 2.0f, 10.0f}) {
        const auto incidence = onAxis(distance, 0.0f);
        Assert::AreEqual(1.0f, incidence.factor, 1e-5f, L"on the axis", LINE_INFO());
        Assert::AreEqual(0.0f, length3(incidence.direction - OneY<Float4>()), 1e-6f, L"from the lens", LINE_INFO());
        Assert::AreEqual(distance, incidence.shadowDistance, 1e-5f, L"to the shutter", LINE_INFO());
        Assert::IsTrue(onAxis(distance, 0.45f).factor > 0.0f, L"inside the beam", LINE_INFO());
        Assert::AreEqual(0.0f, onAxis(distance, 0.55f).factor, L"beyond it", LINE_INFO());
      }
    }
  };
}
