#include "raytracing_tests.h"

#include <raytracing/common/float_array.h>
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
      value.length = One<Float>();
      value.shutterHalfSize = Float4(Half<Float>(), Half<Float>(), Zero<Float>(), Zero<Float>());
      return value;
    }

    // The unit direction out of the shutter of pointSpot with the slopes along its tangents (x and z)
    static Float4 direction(const Float slopeU, const Float slopeV) {
      return normalize3(Float4(slopeU, NegativeOne<Float>(), slopeV, Zero<Float>()));
    }

    static Float degrees(const Float value) {
      return value * std::numbers::pi_v<Float> / static_cast<Float>(180);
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
      Assert::AreEqual(
          Zero<Float>(), length3(cross3(spot.tangentU, spot.tangentV) - spot.axis), static_cast<Float>(1e-6), L"u x v",
          LINE_INFO()
      );
      Assert::IsTrue(spot.pointEmitter(), L"a point emitter", LINE_INFO());
    }

    TEST_METHOD(anEmitterWithoutAreaIsAPoint) {
      auto spot = SpotLightGeometry();
      spot.emitterShape = SpotShape::Rectangle;
      spot.emitterHalfSize = Float4(static_cast<Float>(0.1), Zero<Float>(), Zero<Float>(), Zero<Float>());
      Assert::IsTrue(spot.pointEmitter(), L"a rectangle with a side 0", LINE_INFO());
      spot.emitterHalfSize = Float4(static_cast<Float>(0.1), static_cast<Float>(0.2), Zero<Float>(), Zero<Float>());
      Assert::IsFalse(spot.pointEmitter(), L"a rectangle", LINE_INFO());
      Assert::AreEqual(
          static_cast<Float>(0.08), spot.emitterArea(), static_cast<Float>(1e-7), L"its area", LINE_INFO()
      );
      spot.emitterShape = SpotShape::Disc;
      Assert::AreEqual(
          std::numbers::pi_v<Float> * static_cast<Float>(0.01), spot.emitterArea(), static_cast<Float>(1e-7),
          L"a disc's area", LINE_INFO()
      );
    }

    TEST_METHOD(emitterLiesItsLengthBehindTheShutter) {
      const auto spot = pointSpot();
      Assert::AreEqual(
          Zero<Float>(), length3(spot.emitterOffset() - OneY<Float4>()), static_cast<Float>(1e-6), L"offset",
          LINE_INFO()
      );
    }

    TEST_METHOD(pointEmitterLightsItsConeByTheCosineToTheAxis) {
      const auto spot = pointSpot();
      // the point 2 below the shutter, 3 below the emitter
      const auto at = [&spot](const Float angle) {
        return spot.pointEmitterFactor(
            Float4(static_cast<Float>(3) * std::tan(degrees(angle)), NegativeTwo<Float>(), Zero<Float>(), Zero<Float>())
        );
      };
      Assert::AreEqual(One<Float>(), at(Zero<Float>()), static_cast<Float>(1e-6), L"on the axis", LINE_INFO());
      Assert::AreEqual(
          std::cos(degrees(static_cast<Float>(20))), at(static_cast<Float>(20)), static_cast<Float>(1e-6),
          L"inside the cone", LINE_INFO()
      );
      Assert::AreEqual(
          std::cos(degrees(static_cast<Float>(26))), at(static_cast<Float>(26)), static_cast<Float>(1e-6),
          L"at its edge", LINE_INFO()
      );
      Assert::AreEqual(Zero<Float>(), at(static_cast<Float>(27)), static_cast<Float>(1e-6), L"outside", LINE_INFO());
      Assert::AreEqual(
          Zero<Float>(), spot.pointEmitterFactor(Float4(Zero<Float>(), Half<Float>(), Zero<Float>(), Zero<Float>())),
          static_cast<Float>(1e-6), L"behind the shutter", LINE_INFO()
      );
    }

    TEST_METHOD(pointEmitterBehindARectangleShutterLightsAPyramid) {
      auto spot = pointSpot();
      spot.shutterShape = SpotShape::Rectangle;
      spot.shutterHalfSize = Float4(Half<Float>(), static_cast<Float>(0.25), Zero<Float>(), Zero<Float>());
      // slopes up to 0.5 along u and 0.25 along v; the corner's direction passes, beyond either side doesn't
      Assert::IsTrue(
          spot.pointEmitterFactor(Float4(
              static_cast<Float>(0.45 * 3.0), NegativeTwo<Float>(), static_cast<Float>(0.2 * 3.0),
              Zero<Float>()
          )) > Zero<Float>(),
          L"the corner", LINE_INFO()
      );
      Assert::AreEqual(
          Zero<Float>(),
          spot.pointEmitterFactor(Float4(
              Zero<Float>(), NegativeTwo<Float>(), static_cast<Float>(0.3 * 3.0), Zero<Float>()
          )),
          static_cast<Float>(1e-6), L"beyond v", LINE_INFO()
      );
      Assert::AreEqual(
          Zero<Float>(),
          spot.pointEmitterFactor(Float4(
              static_cast<Float>(0.55 * 3.0), NegativeTwo<Float>(), Zero<Float>(), Zero<Float>()
          )),
          static_cast<Float>(1e-6), L"beyond u", LINE_INFO()
      );
      spot.shutterHalfSize = Float4(Half<Float>(), Zero<Float>(), Zero<Float>(), Zero<Float>());
      Assert::AreEqual(
          Zero<Float>(),
          spot.pointEmitterFactor(Float4(Zero<Float>(), NegativeTwo<Float>(), Zero<Float>(), Zero<Float>())),
          static_cast<Float>(1e-6), L"a closed shutter", LINE_INFO()
      );
    }

    TEST_METHOD(honeycombPassesLessTowardsItsCutoff) {
      auto spot = pointSpot();
      const auto cutoff = std::tan(degrees(static_cast<Float>(30)));
      spot.honeycombSlope = One<Float>() / cutoff;
      Assert::AreEqual(
          One<Float>(), spot.transmission(direction(Zero<Float>(), Zero<Float>())), static_cast<Float>(1e-6),
          L"along the axis", LINE_INFO()
      );
      Assert::AreEqual(
          Half<Float>(), spot.transmission(direction(Half<Float>() * cutoff, Zero<Float>())), static_cast<Float>(1e-6),
          L"half way along u", LINE_INFO()
      );
      Assert::AreEqual(
          static_cast<Float>(0.25), spot.transmission(direction(Half<Float>() * cutoff, -Half<Float>() * cutoff)),
          static_cast<Float>(1e-6), L"half way along both", LINE_INFO()
      );
      Assert::AreEqual(
          Zero<Float>(), spot.transmission(direction(Zero<Float>(), static_cast<Float>(1.1) * cutoff)),
          static_cast<Float>(1e-6), L"beyond the cutoff", LINE_INFO()
      );
      Assert::AreEqual(
          Zero<Float>(), spot.transmission(OneY<Float4>()), static_cast<Float>(1e-6), L"backwards", LINE_INFO()
      );
    }

    TEST_METHOD(withoutHoneycombEveryDirectionOutOfTheShutterPasses) {
      const auto spot = pointSpot();
      Assert::AreEqual(
          One<Float>(), spot.transmission(direction(static_cast<Float>(3), NegativeTwo<Float>())),
          static_cast<Float>(1e-6), L"far off the axis", LINE_INFO()
      );
      Assert::AreEqual(
          Zero<Float>(), spot.transmission(Float4(One<Float>(), static_cast<Float>(0.1), Zero<Float>(), Zero<Float>())),
          static_cast<Float>(1e-6), L"backwards", LINE_INFO()
      );
    }

    TEST_METHOD(transmissionInLanesIsTheTransmissionOfEachDirection) {
      auto spot = pointSpot();
      spot.honeycombSlope = OneHalf<Float>();
      Float3 directions[Float3x8::SIZE_SOA];
      for (ASizeT lane = 0; lane < Float3x8::SIZE_SOA; ++lane) {
        const auto slope = static_cast<Float>(0.1) * static_cast<Float>(lane) - static_cast<Float>(0.3);
        directions[lane] = convert<Float3>(direction(slope, Half<Float>() * slope));
      }
      directions[7] = OneY<Float3>();
      alignas(YMM_ALIGNMENT) Float transmissions[Float3x8::SIZE_SOA];
      store(spot.transmission(Float3x8(directions)), transmissions);
      for (ASizeT lane = 0; lane < Float3x8::SIZE_SOA; ++lane) {
        Assert::AreEqual(
            spot.transmission(convert<Float4>(directions[lane])), transmissions[lane], static_cast<Float>(1e-6),
            L"lane", LINE_INFO()
        );
      }
    }

    TEST_METHOD(frameCoordinatesRunAlongTheTangentsAndTheAxis) {
      const auto spot = pointSpot();
      const auto coordinates = spot.frameCoordinates(
          Float4(static_cast<Float>(0.3), NegativeTwo<Float>(), static_cast<Float>(0.4), One<Float>())
      );
      Assert::AreEqual(static_cast<Float>(0.3), x(coordinates), static_cast<Float>(1e-6), L"along u (x)", LINE_INFO());
      Assert::AreEqual(static_cast<Float>(0.4), y(coordinates), static_cast<Float>(1e-6), L"along v (z)", LINE_INFO());
      Assert::AreEqual(Two<Float>(), z(coordinates), static_cast<Float>(1e-6), L"along the axis (down)", LINE_INFO());
      Assert::AreEqual(Zero<Float>(), w(coordinates), L"w", LINE_INFO());
    }

    TEST_METHOD(outlinesHoldTheirPoints) {
      auto spot = pointSpot();
      Assert::IsTrue(
          spot.withinShutter(
              Float4(static_cast<Float>(0.3), static_cast<Float>(0.39), static_cast<Float>(7), Zero<Float>()),
              Zero<Float>()
          ),
          L"inside the disc", LINE_INFO()
      );
      Assert::IsFalse(
          spot.withinShutter(
              Float4(static_cast<Float>(0.3), static_cast<Float>(0.41), Zero<Float>(), Zero<Float>()), Zero<Float>()
          ),
          L"outside it", LINE_INFO()
      );
      Assert::IsTrue(
          spot.withinShutter(
              Float4(static_cast<Float>(0.3), static_cast<Float>(0.41), Zero<Float>(), Zero<Float>()),
              static_cast<Float>(0.02)
          ),
          L"within the margin", LINE_INFO()
      );
      spot.shutterShape = SpotShape::Rectangle;
      spot.shutterHalfSize = Float4(Half<Float>(), static_cast<Float>(0.25), Zero<Float>(), Zero<Float>());
      Assert::IsTrue(
          spot.withinShutter(
              Float4(static_cast<Float>(-0.45), static_cast<Float>(0.24), Zero<Float>(), Zero<Float>()), Zero<Float>()
          ),
          L"inside the rectangle", LINE_INFO()
      );
      Assert::IsFalse(
          spot.withinShutter(
              Float4(static_cast<Float>(0.1), static_cast<Float>(-0.26), Zero<Float>(), Zero<Float>()), Zero<Float>()
          ),
          L"beyond v", LINE_INFO()
      );
      spot.emitterHalfSize = Float4(static_cast<Float>(0.2), static_cast<Float>(0.2), Zero<Float>(), Zero<Float>());
      Assert::IsTrue(
          spot.withinEmitter(Float4(static_cast<Float>(0.1), static_cast<Float>(0.1), Zero<Float>(), Zero<Float>())),
          L"inside the emitter's disc", LINE_INFO()
      );
      Assert::IsFalse(
          spot.withinEmitter(Float4(static_cast<Float>(0.2), static_cast<Float>(0.1), Zero<Float>(), Zero<Float>())),
          L"outside it", LINE_INFO()
      );
    }

    TEST_METHOD(theOpeningShowsTheEmitterBehindIt) {
      // a disc emitter of radius 0.2 1 above the shutter, the spot aimed down: rays up into the opening
      auto spot = pointSpot();
      spot.emitterHalfSize = Float4(static_cast<Float>(0.2), static_cast<Float>(0.2), Zero<Float>(), Zero<Float>());
      const auto atCenter = [&spot](const Float4 &direction) {
        return spot.openingView(Zero<Float4>(), direction, -direction * static_cast<Float>(10)).factor;
      };
      Assert::AreEqual(
          One<Float>(), atCenter(OneY<Float4>()), static_cast<Float>(1e-6), L"along the axis", LINE_INFO()
      );
      Assert::AreEqual(
          One<Float>(),
          atCenter(normalize3(Float4(static_cast<Float>(0.15), One<Float>(), Zero<Float>(), Zero<Float>()))),
          static_cast<Float>(1e-6), L"the emitter's side", LINE_INFO()
      );
      Assert::AreEqual(
          Zero<Float>(),
          atCenter(normalize3(Float4(static_cast<Float>(0.25), One<Float>(), Zero<Float>(), Zero<Float>()))),
          static_cast<Float>(1e-6), L"the black hull", LINE_INFO()
      );
      Assert::AreEqual(
          Zero<Float>(), atCenter(-OneY<Float4>()), static_cast<Float>(1e-6), L"from behind the shutter", LINE_INFO()
      );
      // from the opening's rim, the direction towards the emitter's center
      Assert::AreEqual(
          One<Float>(),
          spot.openingView(
                  Float4(static_cast<Float>(0.4), Zero<Float>(), Zero<Float>(), Zero<Float>()),
                  Float4(static_cast<Float>(-0.4), One<Float>(), Zero<Float>(), Zero<Float>()),
                  Float4(static_cast<Float>(4.4), static_cast<Float>(-10), Zero<Float>(), Zero<Float>())
          )
              .factor,
          static_cast<Float>(1e-6), L"a direction of any length", LINE_INFO()
      );

      spot.honeycombSlope = Two<Float>();
      Assert::AreEqual(
          spot.transmission(
              normalize3(Float4(static_cast<Float>(-0.15), NegativeOne<Float>(), Zero<Float>(), Zero<Float>()))
          ),
          atCenter(normalize3(Float4(static_cast<Float>(0.15), One<Float>(), Zero<Float>(), Zero<Float>()))),
          static_cast<Float>(1e-6), L"the honeycomb's transmission", LINE_INFO()
      );

      spot.emitterShape = SpotShape::Rectangle;
      spot.emitterHalfSize = Float4(static_cast<Float>(0.2), static_cast<Float>(0.1), Zero<Float>(), Zero<Float>());
      spot.honeycombSlope = Zero<Float>();
      Assert::AreEqual(
          One<Float>(),
          atCenter(Float4(static_cast<Float>(0.15), One<Float>(), static_cast<Float>(0.05), Zero<Float>())),
          static_cast<Float>(1e-6), L"inside the rectangle", LINE_INFO()
      );
      Assert::AreEqual(
          Zero<Float>(),
          atCenter(Float4(static_cast<Float>(0.15), One<Float>(), static_cast<Float>(0.15), Zero<Float>())),
          static_cast<Float>(1e-6), L"beyond v", LINE_INFO()
      );

      Assert::AreEqual(Zero<Float>(), pointSpot().openingView(Zero<Float4>(), OneY<Float4>(), -OneY<Float4>()).factor,
                       L"a point emitter: no radiance", LINE_INFO());
    }

    TEST_METHOD(aLensBendsTheRaysIntoTheHullTowardsTheAxis) {
      // a disc emitter of radius 0.2 1 above the shutter, a lens of focal length 0.5: a ray parallel to the axis at
      // the offset 0.3 crosses the axis 0.5 into the hull and meets the emitter at -0.3; at 0.5 it meets it at -0.5
      auto spot = pointSpot();
      spot.emitterHalfSize = Float4(static_cast<Float>(0.2), static_cast<Float>(0.2), Zero<Float>(), Zero<Float>());
      spot.lensPower = Two<Float>();
      const auto up = OneY<Float4>();
      Assert::AreEqual(
          One<Float>(),
          spot.openingView(Float4(static_cast<Float>(0.15), Zero<Float>(), Zero<Float>(), Zero<Float>()), up, -up)
              .factor,
          static_cast<Float>(1e-6), L"near the axis", LINE_INFO()
      );
      Assert::AreEqual(
          Zero<Float>(),
          spot.openingView(Float4(static_cast<Float>(0.45), Zero<Float>(), Zero<Float>(), Zero<Float>()), up, -up)
              .factor,
          static_cast<Float>(1e-6), L"beyond the emitter's image", LINE_INFO()
      );
      // without the lens, the same ray at 0.15 meets the emitter at 0.15, at 0.25 the hull
      spot.lensPower = Zero<Float>();
      Assert::AreEqual(
          Zero<Float>(),
          spot.openingView(Float4(static_cast<Float>(0.25), Zero<Float>(), Zero<Float>(), Zero<Float>()), up, -up)
              .factor,
          static_cast<Float>(1e-6), L"no lens", LINE_INFO()
      );
    }

    TEST_METHOD(barnDoorsBlockTheRaysTheyHide) {
      auto spot = pointSpot();
      spot.emitterHalfSize = Float4(static_cast<Float>(0.4), static_cast<Float>(0.4), Zero<Float>(), Zero<Float>());
      spot.barnDoorHalfSize = Float4(Half<Float>(), static_cast<Float>(0.1), Zero<Float>(), Zero<Float>());
      spot.barnDoorDistance = Half<Float>();
      const auto direction = normalize3(Float4(Zero<Float>(), One<Float>(), static_cast<Float>(0.15), Zero<Float>()));
      // from 1 below the shutter, the ray crosses the opening's plane at 0.075 along v: inside; along u at 0.15 too
      Assert::AreEqual(
          One<Float>(),
          spot.openingView(
                  Zero<Float4>(), direction,
                  Float4(Zero<Float>(), NegativeOne<Float>(), static_cast<Float>(-0.15), Zero<Float>())
          )
              .factor,
          static_cast<Float>(1e-6), L"through the opening", LINE_INFO()
      );
      const auto steep = normalize3(Float4(Zero<Float>(), One<Float>(), static_cast<Float>(0.3), Zero<Float>()));
      Assert::AreEqual(
          Zero<Float>(),
          spot.openingView(
                  Zero<Float4>(), steep,
                  Float4(Zero<Float>(), NegativeOne<Float>(), static_cast<Float>(-0.3), Zero<Float>())
          )
              .factor,
          static_cast<Float>(1e-6), L"hidden by a flap", LINE_INFO()
      );
      // a ray from between the flaps
      Assert::AreEqual(
          One<Float>(),
          spot.openingView(
                  Zero<Float4>(), steep,
                  Float4(Zero<Float>(), static_cast<Float>(-0.2), static_cast<Float>(-0.06), Zero<Float>())
          )
              .factor,
          static_cast<Float>(1e-6), L"from between the flaps", LINE_INFO()
      );
      // 0.3 in front of the shutter the flaps reach 0.26 along v
      Assert::IsTrue(
          spot.betweenBarnDoors(
              Float4(Zero<Float>(), static_cast<Float>(0.25), static_cast<Float>(0.3), Zero<Float>())
          ),
          L"between the flaps", LINE_INFO()
      );
      Assert::IsFalse(
          spot.betweenBarnDoors(
              Float4(Zero<Float>(), static_cast<Float>(0.27), static_cast<Float>(0.3), Zero<Float>())
          ),
          L"beside them", LINE_INFO()
      );
    }

    TEST_METHOD(aTiltedShuttersFrameTurnsAboutItsSides) {
      auto spot = pointSpot();
      spot.shutterTilt = Float4(
          std::cos(static_cast<Float>(0.3)), std::sin(static_cast<Float>(0.3)), std::cos(static_cast<Float>(0.2)),
          std::sin(static_cast<Float>(0.2))
      );
      Assert::IsTrue(spot.tilted(), L"tilted", LINE_INFO());
      Assert::IsTrue(spot.extended(), L"beyond the lanes", LINE_INFO());
      const auto u = spot.shutterTangentU();
      const auto v = spot.shutterTangentV();
      const auto normal = spot.shutterNormal();
      Assert::AreEqual(Zero<Float>(), length3(cross3(u, v) - normal), static_cast<Float>(1e-6), L"u x v", LINE_INFO());
      Assert::AreEqual(
          std::cos(static_cast<Float>(0.3)) * std::cos(static_cast<Float>(0.2)), dot3(normal, spot.axis),
          static_cast<Float>(1e-6), L"its normal's cosine", LINE_INFO()
      );
      Assert::IsFalse(SpotLightGeometry().tilted(), L"untilted", LINE_INFO());
      Assert::IsFalse(SpotLightGeometry().extended(), L"plain", LINE_INFO());
    }

    TEST_METHOD(aPlainPointEmittersIncidenceIsItsConesFactorOverTheSquaredDistance) {
      const auto spot = pointSpot();
      const auto point = Float4(static_cast<Float>(0.3), NegativeTwo<Float>(), static_cast<Float>(0.2), Zero<Float>());
      const auto incidence = spot.pointEmitterIncidence(point);
      const auto toEmitter = spot.emitterOffset() - point;
      Assert::AreEqual(
          spot.pointEmitterFactor(point) / dot3(toEmitter, toEmitter), incidence.factor, static_cast<Float>(1e-6),
          L"the factor", LINE_INFO()
      );
      Assert::AreEqual(
          Zero<Float>(), length3(incidence.direction - normalize3(toEmitter)), static_cast<Float>(1e-6),
          L"towards the emitter", LINE_INFO()
      );
      // its shadow ray ends at the shutter, 2 of the 3 along the axis
      Assert::AreEqual(
          length3(toEmitter) * Two<Float>() / static_cast<Float>(3), incidence.shadowDistance, static_cast<Float>(1e-5),
          L"at the shutter", LINE_INFO()
      );
    }

    TEST_METHOD(aGreyscaleGoboLetsItsImagesValuesPass) {
      // in the shutter's plane, spanning its bounding square (radius 0.5): u -0.3 black, 0.3 white, beyond 0.5 opaque
      auto spot = pointSpot();
      spot.gobo = halfGobo();
      spot.goboPlane = SpotGoboPlane::Shutter;
      Assert::IsTrue(spot.extended(), L"beyond the lanes", LINE_INFO());
      Assert::AreEqual(
          Zero<Float>(),
          spot.goboTransmission(Float4(static_cast<Float>(-0.3), static_cast<Float>(0.1), Zero<Float>(), Zero<Float>()))
              .peak,
          static_cast<Float>(1e-6), L"black", LINE_INFO()
      );
      Assert::AreEqual(
          One<Float>(),
          spot.goboTransmission(Float4(static_cast<Float>(0.3), static_cast<Float>(0.1), Zero<Float>(), Zero<Float>()))
              .peak,
          static_cast<Float>(1e-6), L"white", LINE_INFO()
      );
      Assert::AreEqual(
          Zero<Float>(),
          spot.goboTransmission(Float4(static_cast<Float>(0.6), Zero<Float>(), Zero<Float>(), Zero<Float>())).peak,
          static_cast<Float>(1e-6), L"beyond it", LINE_INFO()
      );
      spot.goboTurn = Float4(NegativeOne<Float>(), Zero<Float>(), Zero<Float>(), Zero<Float>());
      Assert::AreEqual(
          One<Float>(),
          spot.goboTransmission(Float4(static_cast<Float>(-0.3), static_cast<Float>(0.1), Zero<Float>(), Zero<Float>()))
              .peak,
          static_cast<Float>(1e-6), L"turned half way", LINE_INFO()
      );
      spot.goboTurn = OneX<Float4>();

      // the point emitter casts it: from 2 below the shutter (3 below the emitter) the line crosses at a third of the
      // offset
      Assert::AreEqual(
          Zero<Float>(),
          spot.pointEmitterIncidence(
                  Float4(static_cast<Float>(-0.9), NegativeTwo<Float>(), Zero<Float>(), Zero<Float>())
          )
              .factor,
          static_cast<Float>(1e-6), L"its shadow", LINE_INFO()
      );
      Assert::IsTrue(
          spot.pointEmitterIncidence(
                  Float4(static_cast<Float>(0.9), NegativeTwo<Float>(), Zero<Float>(), Zero<Float>())
          )
                  .factor
              > Zero<Float>(),
          L"its light", LINE_INFO()
      );
      Assert::AreEqual(
          One<Float>(),
          SpotLightGeometry()
              .goboTransmission(Float4(static_cast<Float>(5), Zero<Float>(), Zero<Float>(), Zero<Float>()))
              .peak,
          L"no gobo", LINE_INFO()
      );
    }

    TEST_METHOD(aColouredGoboColoursTheLightItLetsPass) {
      // the left half red, the right one a dim blue-green, without a channel beyond 1
      auto spot = pointSpot();
      spot.goboPlane = SpotGoboPlane::Shutter;
      spot.gobo = halfGobo();
      Assert::IsFalse(spot.hasColoredGobo(), L"black and white", LINE_INFO());
      Assert::AreEqual(
          Zero<Float>(),
          length3(
              spot.goboTransmission(Float4(static_cast<Float>(0.3), Zero<Float>(), Zero<Float>(), Zero<Float>())).color
              - Float4(1, 1, 1, 0)
          ),
          Zero<Float>(), L"no colour", LINE_INFO()
      );
      spot.gobo = halfGobo(
          Float4(static_cast<Float>(3), static_cast<Float>(0.25), Zero<Float>(), Zero<Float>()),
          Float4(Zero<Float>(), static_cast<Float>(0.2), static_cast<Float>(0.4), Zero<Float>())
      );
      Assert::IsTrue(spot.hasColoredGobo(), L"red and blue-green", LINE_INFO());
      const auto red = spot.goboTransmission(
          Float4(static_cast<Float>(-0.3), static_cast<Float>(0.1), Zero<Float>(), Zero<Float>())
      );
      Assert::AreEqual(One<Float>(), red.peak, static_cast<Float>(1e-6), L"all of the red", LINE_INFO());
      Assert::AreEqual(
          Zero<Float>(),
          length3(red.color - Float4(One<Float>(), static_cast<Float>(0.25), Zero<Float>(), Zero<Float>())),
          static_cast<Float>(1e-6), L"red, its green clamped", LINE_INFO()
      );
      const auto blue =
          spot.goboTransmission(Float4(static_cast<Float>(0.3), static_cast<Float>(0.1), Zero<Float>(), Zero<Float>()));
      Assert::AreEqual(static_cast<Float>(0.4), blue.peak, static_cast<Float>(1e-6), L"its blue", LINE_INFO());
      Assert::AreEqual(
          Zero<Float>(),
          length3(blue.color - Float4(Zero<Float>(), static_cast<Float>(0.2), static_cast<Float>(0.4), Zero<Float>())),
          static_cast<Float>(1e-6), L"its colour", LINE_INFO()
      );
      const auto beyond =
          spot.goboTransmission(Float4(static_cast<Float>(0.6), Zero<Float>(), Zero<Float>(), Zero<Float>()));
      Assert::AreEqual(Zero<Float>(), beyond.peak, Zero<Float>(), L"opaque beyond it", LINE_INFO());

      // the point emitter's light takes the colour where it crosses
      const auto incidence = spot.pointEmitterIncidence(
          Float4(static_cast<Float>(0.9), NegativeTwo<Float>(), Zero<Float>(), Zero<Float>())
      );
      Assert::AreEqual(
          Zero<Float>(),
          length3(incidence.goboColor -
                  Float4(Zero<Float>(), static_cast<Float>(0.2), static_cast<Float>(0.4), Zero<Float>())),
          static_cast<Float>(1e-6), L"on the point", LINE_INFO()
      );
      Assert::IsTrue(incidence.factor > Zero<Float>(), L"lit", LINE_INFO());
    }

    TEST_METHOD(aPointEmittersLightThroughATiltedLensKeepsItsFlux) {
      // the lens tilted by 25 and -15 degrees, a point emitter 1 behind its center: the light through a small square of
      // the lens, its flux the emitter's intensity (the cosine to the axis) over the square's solid angle, arrives on
      // the parallelogram where the square's corners' bent rays reach a plane parallel to the lens
      auto spot = pointSpot();
      spot.shutterTilt = Float4(
          std::cos(degrees(static_cast<Float>(25))), std::sin(degrees(static_cast<Float>(25))),
          std::cos(degrees(static_cast<Float>(-15))), std::sin(degrees(static_cast<Float>(-15)))
      );
      const auto normal = spot.shutterNormal();
      const auto u = spot.shutterTangentU();
      const auto v = spot.shutterTangentV();
      const auto emitter = spot.emitterOffset();
      for (const auto power : floatArray({0.0, 0.8, 1.6, 2.5})) {
        spot.lensPower = power;
        for (const auto height : floatArray({0.7, 3.0})) {
          // where the light through the lens's point at (s, t) arrives
          const auto arrival = [&](const Float s, const Float t) {
            const auto onLens = u * s + v * t;
            const auto in = onLens - emitter;
            const auto out = in / dot3(in, normal) - onLens * power;
            return onLens + out * height;
          };
          const auto s = static_cast<Float>(0.21);
          const auto t = static_cast<Float>(-0.13);
          const auto point = arrival(s, t);
          const auto step = static_cast<Float>(0.01);
          const auto alongS = (arrival(s + step, t) - arrival(s - step, t)) / (Two<Float>() * step);
          const auto alongT = (arrival(s, t + step) - arrival(s, t - step)) / (Two<Float>() * step);
          const auto spread = length3(cross3(alongS, alongT));
          const auto in = u * s + v * t - emitter;
          const auto distance = length3(in);
          const auto flux = dot3(in, spot.axis) / distance * dot3(in, normal) / distance / sqr(distance);
          const auto incidence = spot.pointEmitterIncidence(point);
          Assert::AreEqual(
              flux / spread, incidence.factor * -dot3(incidence.direction, normal),
              static_cast<Float>(2e-3) * flux / spread, L"the flux per area", LINE_INFO()
          );
          Assert::AreEqual(
              Zero<Float>(), length3(cross3(incidence.direction, point - (u * s + v * t))) / length3(point),
              static_cast<Float>(2e-4), L"from the lens's point", LINE_INFO()
          );
        }
      }
    }

    TEST_METHOD(aGoboInTheGateShowsWhereTheRayMeetsTheEmitter) {
      // a disc emitter of radius 0.2 (the gobo's square: texture u 0.5 + u / 0.4), 1 above the shutter
      auto spot = pointSpot();
      spot.emitterHalfSize = Float4(static_cast<Float>(0.2), static_cast<Float>(0.2), Zero<Float>(), Zero<Float>());
      spot.gobo = halfGobo();
      const auto up = OneY<Float4>();
      Assert::AreEqual(
          One<Float>(),
          spot.goboAlong(Float4(static_cast<Float>(0.1), Zero<Float>(), Zero<Float>(), Zero<Float>()), up).peak,
          static_cast<Float>(1e-6), L"white at 0.1", LINE_INFO()
      );
      Assert::AreEqual(
          Zero<Float>(),
          spot.goboAlong(Float4(static_cast<Float>(-0.1), Zero<Float>(), Zero<Float>(), Zero<Float>()), up).peak,
          static_cast<Float>(1e-6), L"black at -0.1", LINE_INFO()
      );
      Assert::AreEqual(
          One<Float>(),
          spot.openingView(Float4(static_cast<Float>(0.1), Zero<Float>(), Zero<Float>(), Zero<Float>()), up, -up)
              .factor,
          static_cast<Float>(1e-6), L"the opening", LINE_INFO()
      );
      Assert::AreEqual(
          Zero<Float>(),
          spot.openingView(Float4(static_cast<Float>(-0.1), Zero<Float>(), Zero<Float>(), Zero<Float>()), up, -up)
              .factor,
          static_cast<Float>(1e-6), L"the opening's shadow", LINE_INFO()
      );
      // a lens of focal length 0.5 bends the ray at 0.1 to -0.1 at the emitter
      spot.lensPower = Two<Float>();
      Assert::AreEqual(
          Zero<Float>(),
          spot.goboAlong(Float4(static_cast<Float>(0.1), Zero<Float>(), Zero<Float>(), Zero<Float>()), up).peak,
          static_cast<Float>(1e-6), L"through the lens", LINE_INFO()
      );
      Assert::AreEqual(
          Zero<Float>(),
          spot.goboAlong(Float4(static_cast<Float>(0.1), Zero<Float>(), Zero<Float>(), Zero<Float>()), -up).peak,
          static_cast<Float>(1e-6), L"out of the hull", LINE_INFO()
      );
    }

    TEST_METHOD(aGoboInTheGateShowsWhereAMirroredRayMeetsTheEmitter) {
      // rectangles, whose walls come as mirror images: from 0.5 at the opening to 0.2 at the emitter, 1 above it. A ray
      // straight up at 0.3 meets its wall at the height 2 / 3 and goes on to 0.0802 at the emitter, where the gobo's
      // two halves blend: 0.901 of the bright one
      auto spot = pointSpot();
      spot.shutterShape = SpotShape::Rectangle;
      spot.emitterShape = SpotShape::Rectangle;
      spot.emitterHalfSize = Float4(static_cast<Float>(0.2), static_cast<Float>(0.2), Zero<Float>(), Zero<Float>());
      spot.gobo = halfGobo();
      spot.buildHull(zeroW(Float4(static_cast<Float>(0.9))));
      Assert::IsTrue(spot.mirrorImages(), L"mirror images", LINE_INFO());
      const auto us = floatArray({0.1, -0.1, 0.3, -0.3, 0.3, -0.3, 0.1, -0.1});
      Float3x8 onShutter(Zero<Float3>());
      for (auto lane = Zero<ASizeT>(); lane < Float8::SIZE; ++lane) {
        onShutter.soaX[lane] = us[lane];
      }
      const auto seen = spot.goboAlong(onShutter, Float3x8(OneY<Float3>()));
      for (auto lane = Zero<ASizeT>(); lane < Float8::SIZE; ++lane) {
        const auto share = static_cast<Float>(std::abs(us[lane]) > static_cast<Float>(0.2) ? 0.9011 : 1.0);
        Assert::AreEqual(
            us[lane] > Zero<Float>() ? share : One<Float>() - share, seen.peaks[lane], static_cast<Float>(1e-4),
            L"the half on its own side, straight or by its wall", LINE_INFO()
        );
      }
    }

    TEST_METHOD(aPointEmitterInTheLensesFocusLightsAParallelBeam) {
      // focal length 1: the emitter in the focus, a beam of the shutter's cross section (radius 0.5) whose flux per area
      // stays the emitter's intensity per the squared length
      auto spot = pointSpot();
      spot.lensPower = One<Float>();
      const auto onAxis = [&spot](const Float distance, const Float offset) {
        return spot.pointEmitterIncidence(Float4(offset, -distance, Zero<Float>(), Zero<Float>()));
      };
      for (const auto distance : floatArray({0.5, 2.0, 10.0})) {
        const auto incidence = onAxis(distance, Zero<Float>());
        Assert::AreEqual(One<Float>(), incidence.factor, static_cast<Float>(1e-5), L"on the axis", LINE_INFO());
        Assert::AreEqual(
            Zero<Float>(), length3(incidence.direction - OneY<Float4>()), static_cast<Float>(1e-6), L"from the lens",
            LINE_INFO()
        );
        Assert::AreEqual(distance, incidence.shadowDistance, static_cast<Float>(1e-5), L"to the shutter", LINE_INFO());
        Assert::IsTrue(
            onAxis(distance, static_cast<Float>(0.45)).factor > Zero<Float>(), L"inside the beam", LINE_INFO()
        );
        Assert::AreEqual(Zero<Float>(), onAxis(distance, static_cast<Float>(0.55)).factor, L"beyond it", LINE_INFO());
      }
    }
  };
}
