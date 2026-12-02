#include "raytracing_tests.h"

#include <raytracing/shading/SpotHull.h>
#include <raytracing/shading/SpotLightGeometry.h>

#include <cmath>

namespace raytracer::test {
  TEST_CLASS(SpotHullTest) {
    // A spot aimed down: an emitter of half size 0.1 (a disc's radius) 1 behind a shutter of 0.3, so that the walls
    // run out by 0.2 per depth; mirrored
    static SpotLightGeometry mirrored(const SpotShape shape) {
      SpotLightGeometry spot{};
      spot.emitterShape = shape;
      spot.emitterHalfSize = Float4(0.1f, 0.1f, 0.0f, 0.0f);
      spot.shutterShape = shape;
      spot.shutterHalfSize = Float4(0.3f, 0.3f, 0.0f, 0.0f);
      spot.length = 1.0f;
      spot.buildHull(Float4(0.9f, 0.9f, 0.9f, 0.0f));
      return spot;
    }

    struct Path {
      bool hit;
      Float bounces;
      Float emitterU;
    };

    // The path of one ray from the opening's point (u along x) straight into the hull, in lane 0 of 8 alike
    static Path trace(const SpotHull &hull, const Float u, const Float4 &direction, const ASizeT maxBounces) {
      Float3 origins[Float3x8::SIZE_SOA];
      Float3 directions[Float3x8::SIZE_SOA];
      for (ASizeT lane = 0; lane < Float3x8::SIZE_SOA; ++lane) {
        origins[lane] = Float3(u, 0.0f, 0.0f);
        directions[lane] = convert<Float3>(direction);
      }
      const auto paths = hull.trace(Float3x8(origins), Float3x8(directions), maxBounces);
      alignas(YMM_ALIGNMENT) Float bounces[Float8::SIZE];
      alignas(YMM_ALIGNMENT) Float emitterU[Float8::SIZE];
      store(paths.bounces, bounces);
      store(paths.emitterU, emitterU);
      return {(paths.hits & 1u) != 0u, bounces[0], emitterU[0]};
    }

    // Where a ray down the axis from x = 0.25 meets the emitter's plane after bouncing off the wall x = 0.1 + 0.2 (z +
    // 1) at z = -0.25: its normal (1, 0, -0.2) / |..| turns (0, 0, -1) towards -x
    static double expectedU() {
      const double n[3] = {1.0 / std::sqrt(1.04), 0.0, -0.2 / std::sqrt(1.04)};
      const double d[3] = {0.0, 0.0, -1.0};
      const auto dn = d[0] * n[0] + d[2] * n[2];
      const double r[3] = {d[0] - 2.0 * dn * n[0], 0.0, d[2] - 2.0 * dn * n[2]};
      const auto t = 0.75 / -r[2];
      return 0.25 + r[0] * t;
    }

  public:
    TEST_METHOD(straightRaysMeetTheEmitterWithoutBounces) {
      for (const auto shape : {SpotShape::Disc, SpotShape::Rectangle}) {
        const auto spot = mirrored(shape);
        const auto path = trace(*spot.hull, 0.05f, -OneZ<Float4>(), 8);
        Assert::IsTrue(path.hit, L"hits", LINE_INFO());
        Assert::AreEqual(0.0f, path.bounces, L"no bounce", LINE_INFO());
        Assert::AreEqual(0.05f, path.emitterU, 1e-6f, L"below it", LINE_INFO());
      }
    }

    TEST_METHOD(raysBeyondTheEmitterBounceOffTheWallsOntoIt) {
      // the cone (exact) and the pyramid's planes have the same wall in the plane y = 0
      const auto expected = static_cast<Float>(expectedU());
      for (const auto shape : {SpotShape::Disc, SpotShape::Rectangle}) {
        const auto spot = mirrored(shape);
        Assert::AreEqual(shape == SpotShape::Disc, spot.hull->cone, L"a cone between discs", LINE_INFO());
        const auto path = trace(*spot.hull, 0.25f, -OneZ<Float4>(), 8);
        Assert::IsTrue(path.hit, L"hits", LINE_INFO());
        Assert::AreEqual(1.0f, path.bounces, L"one bounce", LINE_INFO());
        Assert::AreEqual(expected, path.emitterU, 1e-5f, L"where the mirror sends it", LINE_INFO());
        Assert::IsFalse(trace(*spot.hull, 0.25f, -OneZ<Float4>(), 0).hit, L"without bounces", LINE_INFO());
      }
    }

    TEST_METHOD(theOpeningShowsTheEmittersReflections) {
      // through the opening at 0.25 straight up into the hull: the emitter after one bounce; a black hull shows none
      auto spot = mirrored(SpotShape::Disc);
      spot.axis = -OneY<Float4>();
      const auto up = OneY<Float4>();
      ASizeT bounces = 7;
      Assert::AreEqual(1.0f, spot.openingFactor(Float4(0.25f, 0.0f, 0.0f, 0.0f), up, -up, &bounces), 1e-6f,
                       L"seen", LINE_INFO());
      Assert::AreEqual(ASizeT{1}, bounces, L"after a bounce", LINE_INFO());
      spot.buildHull(Zero<Float4>());
      Assert::IsFalse(spot.hasReflector(), L"black", LINE_INFO());
      Assert::AreEqual(0.0f, spot.openingFactor(Float4(0.25f, 0.0f, 0.0f, 0.0f), up, -up, &bounces), 1e-6f,
                       L"the black hull", LINE_INFO());
    }
  };
}
