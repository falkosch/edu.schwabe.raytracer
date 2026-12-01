#include "raytracing_tests.h"

#include <raytracing/shading/LightInfo.h>
#include <raytracing/shading/SpotLightPatch.h>
#include <raytracing/shading/sampling.h>

#include <cmath>
#include <numbers>

namespace raytracer::test {
  TEST_CLASS(SpotLightPatchTest) {
    // A spot 2 above the origin aimed down: the emitter (a disc of radius 0.2 or a rectangle of half sizes 0.2 and 0.15)
    // 0.5 behind the shutter (a disc of radius 0.3 or a rectangle of half sizes 0.3 and 0.25), rotated about the axis
    static LightInfo spotLight(const SpotShape emitter, const SpotShape shutter, const Float length = 0.5f) {
      LightInfo light{};
      light.position = Float4(0.0f, 2.0f, 0.0f, 1.0f);
      SpotLightGeometry spot{};
      const auto angle = 0.3f;
      spot.tangentU = Float4(std::cos(angle), 0.0f, -std::sin(angle), 0.0f);
      spot.tangentV = Float4(std::sin(angle), 0.0f, std::cos(angle), 0.0f);
      spot.emitterShape = emitter;
      spot.emitterHalfSize = Float4(0.2f, 0.15f, 0.0f, 0.0f);
      spot.shutterShape = shutter;
      spot.shutterHalfSize = Float4(0.3f, 0.25f, 0.0f, 0.0f);
      spot.length = length;
      light.spot = spot;
      return light;
    }

    static constexpr SpotShape Disc = SpotShape::Disc;
    static constexpr SpotShape Rectangle = SpotShape::Rectangle;

    static double dot(const double (&a)[3], const double (&b)[3]) {
      return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
    }

    static void components(const Float4 &value, double (&out)[3]) {
      out[0] = static_cast<double>(x(value));
      out[1] = static_cast<double>(y(value));
      out[2] = static_cast<double>(z(value));
    }

    // Whether (u, v) lies inside the shape of the half sizes (a disc of the radius halfU)
    static bool inside(const SpotShape shape, const double halfU, const double halfV, const double u, const double v) {
      return shape == Disc ? u * u + v * v <= halfU * halfU : std::abs(u) <= halfU && std::abs(v) <= halfV;
    }

    // The projected solid angle of the part of the emitter that the point sees through the shutter, on a grid of
    // steps x steps cells over the emitter's bounds: the cosines per squared distance of each cell whose center lies in
    // the emitter (the true disc), whose line to the point passes the shutter and lies above the point's horizon
    static double reference(const LightInfo &light, const Float4 &point, const Float4 &normal, const int steps = 800) {
      const auto &spot = *light.spot;
      double axis[3], tu[3], tv[3], n[3], fromShutter[3];
      components(spot.axis, axis);
      components(spot.tangentU, tu);
      components(spot.tangentV, tv);
      components(normal, n);
      components(point - light.position, fromShutter);
      const auto emitterU = static_cast<double>(x(spot.emitterHalfSize));
      const auto emitterV = spot.emitterShape == Disc ? emitterU : static_cast<double>(y(spot.emitterHalfSize));
      const auto shutterU = static_cast<double>(x(spot.shutterHalfSize));
      const auto shutterV = spot.shutterShape == Disc ? shutterU : static_cast<double>(y(spot.shutterHalfSize));
      const auto length = static_cast<double>(spot.length);
      const auto height = dot(fromShutter, axis);
      const auto pointU = dot(fromShutter, tu);
      const auto pointV = dot(fromShutter, tv);
      // the line from the emitter's point to the point crosses the shutter's plane at this share of its way
      const auto crossing = length / (height + length);
      const auto cell = 4.0 * emitterU * emitterV / (static_cast<double>(steps) * steps);
      auto sum = 0.0;
      for (int i = 0; i < steps; ++i) {
        const auto u = -emitterU + (i + 0.5) * 2.0 * emitterU / steps;
        for (int j = 0; j < steps; ++j) {
          const auto v = -emitterV + (j + 0.5) * 2.0 * emitterV / steps;
          if (!inside(spot.emitterShape, emitterU, emitterV, u, v)
              || !inside(spot.shutterShape, shutterU, shutterV, u + (pointU - u) * crossing,
                         v + (pointV - v) * crossing)) {
            continue;
          }
          // the cell's center relative to the point
          double toCell[3];
          for (int k = 0; k < 3; ++k) {
            toCell[k] = -fromShutter[k] - axis[k] * length + tu[k] * u + tv[k] * v;
          }
          const auto distanceSquared = dot(toCell, toCell);
          const auto distance = std::sqrt(distanceSquared);
          const auto cosine = dot(toCell, n) / distance;
          if (cosine <= 0.0) {
            continue;
          }
          sum += cosine * (-dot(toCell, axis) / distance) / distanceSquared * cell;
        }
      }
      return sum;
    }

    static void assertMatchesReference(
        const SpotShape emitter, const SpotShape shutter, const Float4 &point, const Float4 &normal, const wchar_t *what
    ) {
      const auto light = spotLight(emitter, shutter);
      const auto patch = SpotLightPatch(light, point, normal);
      const auto expected = reference(light, point, normal);
      Assert::IsTrue(expected > 0.0, L"the reference sees the emitter", LINE_INFO());
      Assert::AreEqual(expected, static_cast<double>(patch.projectedSolidAngle), 0.01 * expected, what, LINE_INFO());
    }

    static constexpr SpotShape Shapes[2] = {SpotShape::Disc, SpotShape::Rectangle};

  public:
    TEST_METHOD(onTheAxisTheWholeEmitterShows) {
      // the shutter seen from 2 below it covers the emitter: its projection is 1.25 times its size
      const auto point = Float4(0.0f, 0.0f, 0.0f, 1.0f);
      const auto up = Float4(0.0f, 1.0f, 0.0f, 0.0f);
      for (const auto emitter : Shapes) {
        for (const auto shutter : Shapes) {
          assertMatchesReference(emitter, shutter, point, up, L"the whole emitter");
          const auto light = spotLight(emitter, shutter);
          Assert::AreEqual(light.spot->emitterArea(), SpotLightPatch(light, point, up).area, 1e-4f, L"its area",
                           LINE_INFO());
        }
      }
    }

    TEST_METHOD(inThePenumbraPartOfTheEmitterShows) {
      // 1.5 off the axis, the projected shutter is shifted by 0.375: it covers a part of the emitter
      const auto point = Float4(1.2f, 0.0f, 0.9f, 1.0f);
      const auto up = Float4(0.0f, 1.0f, 0.0f, 0.0f);
      for (const auto emitter : Shapes) {
        for (const auto shutter : Shapes) {
          assertMatchesReference(emitter, shutter, point, up, L"a part of the emitter");
          const auto light = spotLight(emitter, shutter);
          const auto patch = SpotLightPatch(light, point, up);
          Assert::IsTrue(patch.area > 0.05f * light.spot->emitterArea() && patch.area < 0.95f * light.spot->emitterArea(),
                         L"a part", LINE_INFO());
        }
      }
    }

    TEST_METHOD(theHorizonCutsThePart) {
      // a normal nearly along x: the horizon passes through the emitter
      const auto point = Float4(0.0f, 0.0f, 0.0f, 1.0f);
      const auto tilted = normalize3(Float4(1.0f, 0.02f, 0.0f, 0.0f));
      for (const auto emitter : Shapes) {
        for (const auto shutter : Shapes) {
          assertMatchesReference(emitter, shutter, point, tilted, L"the part above the horizon");
        }
      }
    }

    TEST_METHOD(tinyEmittersLightAsTheirFarField) {
      // emitters from a hundredth to a millionth of their distance across, all seen through the shutter from a point
      // whose normal leans: their area times the cosines per squared distance, in double, without rounding noise
      const auto point = Float4(0.3f, 0.0f, 0.1f, 1.0f);
      const auto normal = normalize3(Float4(0.5f, 1.0f, 0.2f, 0.0f));
      for (const auto emitter : Shapes) {
        for (const auto size : {0.02f, 1e-3f, 1e-4f, 1e-6f}) {
          auto light = spotLight(emitter, Disc);
          light.spot->emitterHalfSize = Float4(size, 0.7f * size, 0.0f, 0.0f);
          const auto patch = SpotLightPatch(light, point, normal);
          double toCenter[3], n[3], axis[3];
          components(light.position + light.spot->emitterOffset() - point, toCenter);
          components(normal, n);
          components(light.spot->axis, axis);
          const auto distanceSquared = dot(toCenter, toCenter);
          const auto distance = std::sqrt(distanceSquared);
          const auto expected = static_cast<double>(light.spot->emitterArea()) * dot(toCenter, n) / distance
              * -dot(toCenter, axis) / distance / distanceSquared;
          Assert::AreEqual(expected, static_cast<double>(patch.projectedSolidAngle), 1e-3 * expected,
                           L"the far field", LINE_INFO());
        }
      }
    }

    TEST_METHOD(farFieldAndContourIntegralMeet) {
      // just below and just above the size where the far field takes over (a hundredth of the distance): the
      // irradiance per area hardly differs
      const auto point = Float4(0.3f, 0.0f, 0.1f, 1.0f);
      const auto normal = normalize3(Float4(0.5f, 1.0f, 0.2f, 0.0f));
      const auto perArea = [&](const Float radius) {
        auto light = spotLight(Disc, Disc);
        light.spot->emitterHalfSize = Float4(radius, radius, 0.0f, 0.0f);
        const auto patch = SpotLightPatch(light, point, normal);
        return static_cast<double>(patch.projectedSolidAngle) / static_cast<double>(patch.area);
      };
      const auto distance = static_cast<double>(length3(Float4(0.0f, 2.5f, 0.0f, 1.0f) - point));
      const auto below = perArea(static_cast<Float>(0.0099 * distance));
      const auto above = perArea(static_cast<Float>(0.0101 * distance));
      Assert::AreEqual(below, above, 1e-3 * below, L"continuous", LINE_INFO());
    }

    TEST_METHOD(outsideTheFieldNothingShows) {
      const auto up = Float4(0.0f, 1.0f, 0.0f, 0.0f);
      for (const auto emitter : Shapes) {
        for (const auto shutter : Shapes) {
          const auto light = spotLight(emitter, shutter);
          const auto outside = SpotLightPatch(light, Float4(3.5f, 0.0f, 0.0f, 1.0f), up);
          Assert::AreEqual(ASizeT{0}, outside.vertexCount, L"no polygon", LINE_INFO());
          Assert::AreEqual(0.0f, outside.projectedSolidAngle, 0.0f, L"no light", LINE_INFO());
          const auto behind = SpotLightPatch(light, Float4(0.0f, 2.2f, 0.0f, 1.0f), -up);
          Assert::AreEqual(ASizeT{0}, behind.vertexCount, L"behind the shutter", LINE_INFO());
        }
      }
    }

    TEST_METHOD(theFarFieldShowsAllUpToTheBeamAngleAndNothingBeyondTheFieldAngle) {
      // discs of radius 0.2 and 0.3 at the length 0.5: the beam angle's tangent 0.2, the field angle's 1.0
      const auto light = spotLight(Disc, Disc);
      const auto distant = [&light](const Float slope) {
        const auto distance = 1000.0f;
        const auto point = Float4(slope * distance, 2.0f - distance, 0.0f, 1.0f);
        return SpotLightPatch(light, point, normalize3(light.position - point));
      };
      const auto emitterArea = light.spot->emitterArea();
      Assert::AreEqual(emitterArea, distant(0.18f).area, 1e-3f * emitterArea, L"inside the beam", LINE_INFO());
      const auto edge = distant(0.6f).area;
      Assert::IsTrue(edge > 0.1f * emitterArea && edge < 0.9f * emitterArea, L"in the soft edge", LINE_INFO());
      Assert::AreEqual(0.0f, distant(1.02f).area, 0.0f, L"beyond the field", LINE_INFO());
    }

    TEST_METHOD(samplesLieOnThePartAndSpreadEvenlyOverIt) {
      const auto point = Float4(1.2f, 0.0f, 0.9f, 1.0f);
      const auto up = Float4(0.0f, 1.0f, 0.0f, 0.0f);
      for (const auto emitter : Shapes) {
        for (const auto shutter : Shapes) {
          const auto light = spotLight(emitter, shutter);
          const auto &spot = *light.spot;
          const auto patch = SpotLightPatch(light, point, up);
          const auto emitterCenter = light.position + spot.emitterOffset();
          auto mean = Zero<Float4>();
          constexpr ASizeT Blocks = 512;
          for (ASizeT block = 0; block < Blocks; ++block) {
            Float8 xiX, xiY;
            sequencePoints2D(sequenceOffset2D(7u), block * Float3x8::SIZE_SOA, xiX, xiY);
            Float3 toPoints[Float3x8::SIZE_SOA];
            store(patch.samplePoints(xiX, xiY), toPoints);
            for (const auto &toPoint : toPoints) {
              const auto onEmitter = point + convert<Float4>(toPoint) - emitterCenter;
              Assert::AreEqual(0.0f, dot3(onEmitter, spot.axis), 1e-5f, L"in the emitter's plane", LINE_INFO());
              const auto u = dot3(onEmitter, spot.tangentU);
              const auto v = dot3(onEmitter, spot.tangentV);
              // discs as polygons of the disc's area reach a little beyond the circle
              const auto halfU = 1.01f * x(spot.emitterHalfSize);
              const auto halfV = 1.01f * (emitter == Disc ? x(spot.emitterHalfSize) : y(spot.emitterHalfSize));
              Assert::IsTrue(emitter == Disc ? u * u + v * v <= halfU * halfU
                                             : std::abs(u) <= halfU && std::abs(v) <= halfV,
                             L"in the emitter", LINE_INFO());
              mean += zeroW(convert<Float4>(toPoint));
            }
          }
          mean = mean / static_cast<Float>(Blocks * Float3x8::SIZE_SOA);
          Assert::AreEqual(0.0f, length3(mean - patch.centroid), 2e-3f, L"centered on the centroid", LINE_INFO());
        }
      }
    }

    TEST_METHOD(shadowRaysEndAtTheShutter) {
      const auto light = spotLight(Disc, Disc);
      const auto point = Float4(0.3f, 0.0f, 0.1f, 1.0f);
      const auto patch = SpotLightPatch(light, point, Float4(0.0f, 1.0f, 0.0f, 0.0f));
      Float3 directions[Float3x8::SIZE_SOA];
      for (ASizeT lane = 0; lane < Float3x8::SIZE_SOA; ++lane) {
        directions[lane] = convert<Float3>(normalize3(Float4(0.05f * static_cast<Float>(lane), 1.0f, 0.0f, 0.0f)));
      }
      alignas(YMM_ALIGNMENT) Float distances[Float3x8::SIZE_SOA];
      store(patch.shutterDistances(Float3x8(directions)), distances);
      for (ASizeT lane = 0; lane < Float3x8::SIZE_SOA; ++lane) {
        const auto end = point + convert<Float4>(directions[lane]) * distances[lane];
        Assert::AreEqual(2.0f, y(end), 1e-5f, L"in the shutter's plane", LINE_INFO());
      }
    }

    TEST_METHOD(representativePointLiesOnThePart) {
      const auto light = spotLight(Rectangle, Rectangle);
      const auto point = Float4(0.0f, 0.0f, 0.0f, 1.0f);
      const auto patch = SpotLightPatch(light, point, Float4(0.0f, 1.0f, 0.0f, 0.0f));
      // straight up: the emitter's center; far to the side: its edge
      const auto center = patch.representativePoint(Float4(0.0f, 1.0f, 0.0f, 0.0f));
      Assert::AreEqual(0.0f, length3(center - Float4(0.0f, 2.5f, 0.0f, 0.0f)), 1e-5f, L"the center", LINE_INFO());
      const auto edge = patch.representativePoint(normalize3(Float4(1.0f, 0.2f, 0.0f, 0.0f)));
      const auto onEmitter = edge - Float4(0.0f, 2.5f, 0.0f, 0.0f);
      const auto reach = std::max(std::abs(dot3(onEmitter, light.spot->tangentU)) / 0.2f,
                                  std::abs(dot3(onEmitter, light.spot->tangentV)) / 0.15f);
      Assert::AreEqual(1.0f, reach, 1e-4f, L"on the edge", LINE_INFO());
    }

    TEST_METHOD(containsThePointsOfThePart) {
      // from 2 below the shutter all of the rectangle emitter shows: its points along the tangents, 8 edges at a time
      // also for a disc's 32 (rounding in or out of the circle by the polygon)
      const auto point = Float4(0.0f, 0.0f, 0.0f, 1.0f);
      const auto rectangle = SpotLightPatch(spotLight(Rectangle, Rectangle), point, Float4(0.0f, 1.0f, 0.0f, 0.0f));
      Assert::IsTrue(rectangle.contains(0.19f, 0.14f), L"inside, near a corner", LINE_INFO());
      Assert::IsFalse(rectangle.contains(0.21f, 0.0f), L"beyond u", LINE_INFO());
      Assert::IsFalse(rectangle.contains(0.0f, -0.16f), L"beyond v", LINE_INFO());
      const auto disc = SpotLightPatch(spotLight(Disc, Disc), point, Float4(0.0f, 1.0f, 0.0f, 0.0f));
      Assert::AreEqual(ASizeT{SpotLightPatch::DiscEdges}, disc.vertexCount, L"the whole disc", LINE_INFO());
      Assert::IsTrue(disc.contains(0.0f, 0.19f), L"inside the disc", LINE_INFO());
      Assert::IsFalse(disc.contains(0.15f, 0.15f), L"outside it", LINE_INFO());
    }
  };
}
