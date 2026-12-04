#include "raytracing_tests.h"

#include <raytracing/shading/SpotHull.h>
#include <raytracing/shading/SpotLightGeometry.h>
#include <raytracing/shading/sampling.h>

#include <bit>
#include <cmath>

namespace raytracer::test {
  TEST_CLASS(SpotHullTest) {
    // A spot aimed down: an emitter of half size 0.1 (a disc's radius) 1 behind a shutter of 0.3, so that the walls
    // run out by 0.2 per depth; mirrored
    static SpotLightGeometry mirrored(const SpotShape shape) {
      SpotLightGeometry spot{};
      spot.emitterShape = shape;
      spot.emitterHalfSize = Float4(static_cast<Float>(0.1), static_cast<Float>(0.1), Zero<Float>(), Zero<Float>());
      spot.shutterShape = shape;
      spot.shutterHalfSize = Float4(static_cast<Float>(0.3), static_cast<Float>(0.3), Zero<Float>(), Zero<Float>());
      spot.length = One<Float>();
      spot.buildHull(zeroW(Float4(static_cast<Float>(0.9))));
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
        origins[lane] = Float3(u, Zero<Float>(), Zero<Float>());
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
        const auto path = trace(*spot.hull, static_cast<Float>(0.05), -OneZ<Float4>(), 8);
        Assert::IsTrue(path.hit, L"hits", LINE_INFO());
        Assert::AreEqual(Zero<Float>(), path.bounces, L"no bounce", LINE_INFO());
        Assert::AreEqual(static_cast<Float>(0.05), path.emitterU, static_cast<Float>(1e-6), L"below it", LINE_INFO());
      }
    }

    TEST_METHOD(raysBeyondTheEmitterBounceOffTheWallsOntoIt) {
      // the cone (exact) and the pyramid's planes have the same wall in the plane y = 0
      const auto expected = static_cast<Float>(expectedU());
      for (const auto shape : {SpotShape::Disc, SpotShape::Rectangle}) {
        const auto spot = mirrored(shape);
        Assert::AreEqual(shape == SpotShape::Disc, spot.hull->cone, L"a cone between discs", LINE_INFO());
        const auto path = trace(*spot.hull, static_cast<Float>(0.25), -OneZ<Float4>(), 8);
        Assert::IsTrue(path.hit, L"hits", LINE_INFO());
        Assert::AreEqual(One<Float>(), path.bounces, L"one bounce", LINE_INFO());
        Assert::AreEqual(expected, path.emitterU, static_cast<Float>(1e-5), L"where the mirror sends it", LINE_INFO());
        Assert::IsFalse(
            trace(*spot.hull, static_cast<Float>(0.25), -OneZ<Float4>(), 0).hit, L"without bounces", LINE_INFO()
        );
      }
    }

    TEST_METHOD(theOpeningShowsTheEmittersReflections) {
      // through the opening at 0.25 straight up into the hull: the emitter after one bounce; a black hull shows none
      auto spot = mirrored(SpotShape::Disc);
      spot.axis = -OneY<Float4>();
      const auto up = OneY<Float4>();
      const auto view =
          spot.openingView(Float4(static_cast<Float>(0.25), Zero<Float>(), Zero<Float>(), Zero<Float>()), up, -up);
      Assert::AreEqual(One<Float>(), view.factor, static_cast<Float>(1e-6), L"seen", LINE_INFO());
      Assert::AreEqual(ASizeT{1}, view.bounces, L"after a bounce", LINE_INFO());
      spot.buildHull(Zero<Float4>());
      Assert::IsFalse(spot.hasReflector(), L"black", LINE_INFO());
      Assert::AreEqual(
          Zero<Float>(),
          spot.openingView(Float4(static_cast<Float>(0.25), Zero<Float>(), Zero<Float>(), Zero<Float>()), up, -up)
              .factor,
          static_cast<Float>(1e-6), L"the black hull", LINE_INFO()
      );
    }

    TEST_METHOD(allOfTheEmittersLightLeavesThroughTheOpening) {
      // the hull widens towards its opening: its mirrors only collimate, so that all light of the emitter leaves.
      // Traced back, the rays into the opening spread by the cosine over all directions meet the emitter with the
      // probability of its area per the opening's.
      for (const auto emitter : {SpotShape::Disc, SpotShape::Rectangle}) {
        for (const auto shutter : {SpotShape::Disc, SpotShape::Rectangle}) {
          auto spot = mirrored(shutter);
          spot.emitterShape = emitter;
          spot.buildHull(One<Float4>());
          const auto disc = shutter == SpotShape::Disc;
          const auto points = sequenceOffset2D(1u);
          const auto ways = sequenceOffset2D(2u);
          ASizeT hits = 0;
          constexpr ASizeT Rays = 1 << 18;
          for (ASizeT first = 0; first < Rays; first += Float8::SIZE) {
            Float8 xiU, xiV, xiR, xiPhi;
            sequencePoints2D(points, first, xiU, xiV);
            // a second sequence for the directions, its points in another order
            sequencePoints2D(ways, first * 7, xiR, xiPhi);
            Float8 sines, cosines;
            const auto half = Float8(static_cast<Float>(0.3));
            sincos(xiV * Float8(Two<Float>() * Pi<Float>()), sines, cosines);
            const auto radii = vectorization::sqrt(xiU) * half;
            const auto u = disc ? radii * cosines : (xiU * Two<Float8>() - One<Float8>()) * half;
            const auto v = disc ? radii * sines : (xiV * Two<Float8>() - One<Float8>()) * half;
            sincos(xiPhi * Float8(Two<Float>() * Pi<Float>()), sines, cosines);
            const auto slants = vectorization::sqrt(xiR);
            const auto paths = spot.hull->trace(
                Float3x8(u, v, Zero<Float8>()),
                Float3x8(slants * cosines, slants * sines, -vectorization::sqrt(One<Float8>() - xiR)),
                SpotLightGeometry::MaxTracedBounces
            );
            hits += static_cast<ASizeT>(std::popcount(paths.hits));
          }
          const auto expected = spot.emitterArea() / spot.shutterArea();
          Assert::AreEqual(
              expected, static_cast<Float>(hits) / static_cast<Float>(Rays), static_cast<Float>(0.02) * expected,
              L"the emitter's area per the opening's", LINE_INFO()
          );
        }
      }
    }
  };
}
