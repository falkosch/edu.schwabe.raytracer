#include "raytracing_tests.h"

#include <raytracing/common/float_array.h>
#include <raytracing/shading/LightInfo.h>
#include <raytracing/shading/SpotLightPatch.h>

#include <cmath>
#include <numbers>

namespace raytracer::test {
  TEST_CLASS(SpotLightPatchTest) {
    // A spot 2 above the origin aimed down: the emitter (a disc of radius 0.2 or a rectangle of half sizes 0.2 and 0.15)
    // 0.5 behind the shutter (a disc of radius 0.3 or a rectangle of half sizes 0.3 and 0.25), rotated about the axis
    static LightInfo spotLight(const SpotShape emitter, const SpotShape shutter, const Float length = Half<Float>()) {
      LightInfo light{};
      light.position = Float4(Zero<Float>(), Two<Float>(), Zero<Float>(), One<Float>());
      SpotLightGeometry spot{};
      const auto angle = static_cast<Float>(0.3);
      spot.tangentU = Float4(std::cos(angle), Zero<Float>(), -std::sin(angle), Zero<Float>());
      spot.tangentV = Float4(std::sin(angle), Zero<Float>(), std::cos(angle), Zero<Float>());
      spot.emitterShape = emitter;
      spot.emitterHalfSize = Float4(static_cast<Float>(0.2), static_cast<Float>(0.15), Zero<Float>(), Zero<Float>());
      spot.shutterShape = shutter;
      spot.shutterHalfSize = Float4(static_cast<Float>(0.3), static_cast<Float>(0.25), Zero<Float>(), Zero<Float>());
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

    // The projected solid angle of the part of the opening through which the point sees the emitter, on a grid of
    // steps x steps cells over the shutter's bounds in its (tilted) plane: the cosines per squared distance of each cell
    // whose center lies in the shutter (the true disc), above the point's horizon, whose line from the point passes the
    // barn doors and, bent by the lens, meets the emitter (the true disc)
    static double openingReference(const LightInfo &light, const Float4 &point, const Float4 &normal,
                                   const int steps = 700) {
      const auto &spot = *light.spot;
      double axis[3], tu[3], tv[3], su[3], sv[3], sn[3], n[3], fromShutter[3];
      components(spot.axis, axis);
      components(spot.tangentU, tu);
      components(spot.tangentV, tv);
      components(spot.shutterTangentU(), su);
      components(spot.shutterTangentV(), sv);
      components(spot.shutterNormal(), sn);
      components(normal, n);
      components(point - light.position, fromShutter);
      const auto emitterU = static_cast<double>(x(spot.emitterHalfSize));
      const auto emitterV = spot.emitterShape == Disc ? emitterU : static_cast<double>(y(spot.emitterHalfSize));
      const auto shutterU = static_cast<double>(x(spot.shutterHalfSize));
      const auto shutterV = spot.shutterShape == Disc ? shutterU : static_cast<double>(y(spot.shutterHalfSize));
      const auto length = static_cast<double>(spot.length);
      const auto power = static_cast<double>(spot.lensPower);
      const auto barnU = static_cast<double>(x(spot.barnDoorHalfSize));
      const auto barnV = static_cast<double>(y(spot.barnDoorHalfSize));
      const auto barnDistance = static_cast<double>(spot.barnDoorDistance);
      const auto barnDoors = barnU > 0.0 || barnV > 0.0;
      const auto height = dot(fromShutter, sn);
      const auto pointU = dot(fromShutter, su);
      const auto pointV = dot(fromShutter, sv);
      if (barnDoors && height <= barnDistance) {
        // between the flaps: from the shutter's bounding rectangle to the opening
        const auto share = height / barnDistance;
        if (std::abs(pointU) > shutterU + (barnU - shutterU) * share
            || std::abs(pointV) > shutterV + (barnV - shutterV) * share) {
          return 0.0;
        }
      }
      const auto cell = 4.0 * shutterU * shutterV / (static_cast<double>(steps) * steps);
      auto sum = 0.0;
      for (int i = 0; i < steps; ++i) {
        const auto u = -shutterU + (i + 0.5) * 2.0 * shutterU / steps;
        for (int j = 0; j < steps; ++j) {
          const auto v = -shutterV + (j + 0.5) * 2.0 * shutterV / steps;
          if (!inside(spot.shutterShape, shutterU, shutterV, u, v)) {
            continue;
          }
          if (barnDoors && height > barnDistance) {
            const auto share = barnDistance / height;
            if (std::abs(u + (pointU - u) * share) > barnU || std::abs(v + (pointV - v) * share) > barnV) {
              continue;
            }
          }
          double onShutter[3], toCell[3];
          for (int k = 0; k < 3; ++k) {
            onShutter[k] = su[k] * u + sv[k] * v;
            toCell[k] = onShutter[k] - fromShutter[k];
          }
          const auto distanceSquared = dot(toCell, toCell);
          const auto distance = std::sqrt(distanceSquared);
          const auto cosine = dot(toCell, n) / distance;
          const auto shutterCosine = -dot(toCell, sn) / distance;
          if (cosine <= 0.0 || shutterCosine <= 0.0) {
            continue;
          }
          // on into the hull, 1 deep along the shutter's normal, bent by the lens, down to the emitter's plane
          double into[3];
          for (int k = 0; k < 3; ++k) {
            into[k] = toCell[k] / distance / shutterCosine - onShutter[k] * power;
          }
          const auto deep = -dot(into, axis);
          if (deep <= 0.0) {
            continue;
          }
          const auto way = (length + dot(onShutter, axis)) / deep;
          if (!inside(spot.emitterShape, emitterU, emitterV, dot(onShutter, tu) + dot(into, tu) * way,
                      dot(onShutter, tv) + dot(into, tv) * way)) {
            continue;
          }
          sum += cosine * shutterCosine / distanceSquared * cell;
        }
      }
      return sum;
    }

    static void assertMatchesOpening(const LightInfo &light, const Float4 &point, const Float4 &normal,
                                     const wchar_t *what) {
      const auto patch = SpotLightPatch(light, point, normal);
      const auto expected = openingReference(light, point, normal);
      Assert::IsTrue(expected > 0.0, L"the reference sees the emitter", LINE_INFO());
      Assert::AreEqual(expected, static_cast<double>(patch.projectedSolidAngle), 0.015 * expected, what, LINE_INFO());
    }

  public:
    TEST_METHOD(onTheAxisTheWholeEmitterShows) {
      // the shutter seen from 2 below it covers the emitter: its projection is 1.25 times its size
      const auto point = OneW<Float4>();
      const auto up = OneY<Float4>();
      for (const auto emitter : Shapes) {
        for (const auto shutter : Shapes) {
          assertMatchesReference(emitter, shutter, point, up, L"the whole emitter");
          const auto light = spotLight(emitter, shutter);
          // in the shutter's plane, 2 / 2.5 times the emitter's size
          Assert::AreEqual(
              static_cast<Float>(0.64) * light.spot->emitterArea(), SpotLightPatch(light, point, up).area,
              static_cast<Float>(1e-4), L"its image's area", LINE_INFO()
          );
        }
      }
    }

    TEST_METHOD(inThePenumbraPartOfTheEmitterShows) {
      // 1.5 off the axis, the projected shutter is shifted by 0.375: it covers a part of the emitter
      const auto point = Float4(static_cast<Float>(1.2), Zero<Float>(), static_cast<Float>(0.9), One<Float>());
      const auto up = OneY<Float4>();
      for (const auto emitter : Shapes) {
        for (const auto shutter : Shapes) {
          assertMatchesReference(emitter, shutter, point, up, L"a part of the emitter");
          const auto light = spotLight(emitter, shutter);
          const auto patch = SpotLightPatch(light, point, up);
          const auto image = static_cast<Float>(0.64) * light.spot->emitterArea();
          Assert::IsTrue(
              patch.area > static_cast<Float>(0.05) * image && patch.area < static_cast<Float>(0.95) * image, L"a part",
              LINE_INFO()
          );
        }
      }
    }

    TEST_METHOD(theHorizonCutsThePart) {
      // a normal nearly along x: the horizon passes through the emitter
      const auto point = OneW<Float4>();
      const auto tilted = normalize3(Float4(One<Float>(), static_cast<Float>(0.02), Zero<Float>(), Zero<Float>()));
      for (const auto emitter : Shapes) {
        for (const auto shutter : Shapes) {
          assertMatchesReference(emitter, shutter, point, tilted, L"the part above the horizon");
        }
      }
    }

    TEST_METHOD(tinyEmittersLightAsTheirFarField) {
      // emitters from a hundredth to a millionth of their distance across, all seen through the shutter from a point
      // whose normal leans: their area times the cosines per squared distance, in double, without rounding noise
      const auto point = Float4(static_cast<Float>(0.3), Zero<Float>(), static_cast<Float>(0.1), One<Float>());
      const auto normal = normalize3(Float4(Half<Float>(), One<Float>(), static_cast<Float>(0.2), Zero<Float>()));
      for (const auto emitter : Shapes) {
        for (const auto size : floatArray({0.02, 1e-3, 1e-4, 1e-6})) {
          auto light = spotLight(emitter, Disc);
          light.spot->emitterHalfSize = Float4(size, static_cast<Float>(0.7) * size, Zero<Float>(), Zero<Float>());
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
      const auto point = Float4(static_cast<Float>(0.3), Zero<Float>(), static_cast<Float>(0.1), One<Float>());
      const auto normal = normalize3(Float4(Half<Float>(), One<Float>(), static_cast<Float>(0.2), Zero<Float>()));
      const auto perArea = [&](const Float radius) {
        auto light = spotLight(Disc, Disc);
        light.spot->emitterHalfSize = Float4(radius, radius, Zero<Float>(), Zero<Float>());
        const auto patch = SpotLightPatch(light, point, normal);
        return static_cast<double>(patch.projectedSolidAngle) / static_cast<double>(patch.area);
      };
      // the emitter's image in the shutter's plane 2 / 2.5 times its size
      const auto distance =
          static_cast<double>(length3(Float4(Zero<Float>(), Two<Float>(), Zero<Float>(), One<Float>()) - point)) / 0.8;
      const auto below = perArea(static_cast<Float>(0.0098 * distance));
      const auto above = perArea(static_cast<Float>(0.0102 * distance));
      Assert::AreEqual(below, above, 1e-3 * below, L"continuous", LINE_INFO());
    }

    TEST_METHOD(outsideTheFieldNothingShows) {
      const auto up = OneY<Float4>();
      for (const auto emitter : Shapes) {
        for (const auto shutter : Shapes) {
          const auto light = spotLight(emitter, shutter);
          const auto outside =
              SpotLightPatch(light, Float4(static_cast<Float>(3.5), Zero<Float>(), Zero<Float>(), One<Float>()), up);
          Assert::AreEqual(ASizeT{0}, outside.vertexCount, L"no polygon", LINE_INFO());
          Assert::AreEqual(Zero<Float>(), outside.projectedSolidAngle, Zero<Float>(), L"no light", LINE_INFO());
          Assert::IsFalse(outside.contains(Zero<Float>(), Zero<Float>()), L"and no point in it", LINE_INFO());
          Assert::AreEqual(-1, outside.containingBounces(Zero<Float>(), Zero<Float>()), L"nor in a part", LINE_INFO());
          const auto behind =
              SpotLightPatch(light, Float4(Zero<Float>(), static_cast<Float>(2.2), Zero<Float>(), One<Float>()), -up);
          Assert::AreEqual(ASizeT{0}, behind.vertexCount, L"behind the shutter", LINE_INFO());
        }
      }
    }

    TEST_METHOD(theFarFieldShowsAllUpToTheBeamAngleAndNothingBeyondTheFieldAngle) {
      // discs of radius 0.2 and 0.3 at the length 0.5: the beam angle's tangent 0.2, the field angle's 1.0
      const auto light = spotLight(Disc, Disc);
      const auto distant = [&light](const Float slope) {
        const auto distance = static_cast<Float>(1000);
        const auto point = Float4(slope * distance, Two<Float>() - distance, Zero<Float>(), One<Float>());
        return SpotLightPatch(light, point, normalize3(light.position - point));
      };
      // the emitter's image in the shutter's plane, 1000 / 1000.5 times its size
      const auto emitterArea = light.spot->emitterArea() * sqr(static_cast<Float>(1000.0 / 1000.5));
      Assert::AreEqual(
          emitterArea, distant(static_cast<Float>(0.18)).area, static_cast<Float>(1e-3) * emitterArea,
          L"inside the beam", LINE_INFO()
      );
      const auto edge = distant(static_cast<Float>(0.6)).area;
      Assert::IsTrue(
          edge > static_cast<Float>(0.1) * emitterArea && edge < static_cast<Float>(0.9) * emitterArea,
          L"in the soft edge", LINE_INFO()
      );
      Assert::AreEqual(
          Zero<Float>(), distant(static_cast<Float>(1.02)).area, Zero<Float>(), L"beyond the field", LINE_INFO()
      );
    }

    TEST_METHOD(samplesLieOnThePartAndSpreadEvenlyOverIt) {
      const auto point = Float4(static_cast<Float>(1.2), Zero<Float>(), static_cast<Float>(0.9), One<Float>());
      const auto up = OneY<Float4>();
      for (const auto emitter : Shapes) {
        for (const auto shutter : Shapes) {
          const auto light = spotLight(emitter, shutter);
          const auto &spot = *light.spot;
          const auto patch = SpotLightPatch(light, point, up);
          auto mean = Zero<Float4>();
          constexpr ASizeT Blocks = 512;
          for (ASizeT block = 0; block < Blocks; ++block) {
            Float8 xiX, xiY;
            sequencePoints2D(sequenceOffset2D(7u), block * Float3x8::SIZE_SOA, xiX, xiY);
            Float3 toPoints[Float3x8::SIZE_SOA];
            store(patch.samplePoints(xiX, xiY), toPoints);
            for (const auto &toPoint : toPoints) {
              const auto onShutter = point + convert<Float4>(toPoint) - light.position;
              Assert::AreEqual(
                  Zero<Float>(), dot3(onShutter, spot.axis), static_cast<Float>(1e-5), L"in the shutter's plane",
                  LINE_INFO()
              );
              // discs as polygons of the disc's area reach a little beyond the circle
              Assert::IsTrue(
                  spot.withinShutter(
                      spot.frameCoordinates(onShutter), static_cast<Float>(0.01) * x(spot.shutterHalfSize)
                  ),
                  L"in the shutter", LINE_INFO()
              );
              // on through it to the emitter's plane, 0.5 behind it: 1.25 times as far from the point
              const auto onEmitter =
                  point + convert<Float4>(toPoint) * static_cast<Float>(1.25) - light.position - spot.emitterOffset();
              const auto u = dot3(onEmitter, spot.tangentU);
              const auto v = dot3(onEmitter, spot.tangentV);
              const auto halfU = static_cast<Float>(1.01) * x(spot.emitterHalfSize);
              const auto halfV =
                  static_cast<Float>(1.01) * (emitter == Disc ? x(spot.emitterHalfSize) : y(spot.emitterHalfSize));
              Assert::IsTrue(emitter == Disc ? u * u + v * v <= halfU * halfU
                                             : std::abs(u) <= halfU && std::abs(v) <= halfV,
                             L"seeing the emitter", LINE_INFO());
              mean += zeroW(convert<Float4>(toPoint));
            }
          }
          mean = mean / static_cast<Float>(Blocks * Float3x8::SIZE_SOA);
          Assert::AreEqual(
              Zero<Float>(), length3(mean - patch.centroid), static_cast<Float>(2e-3), L"centered on the centroid",
              LINE_INFO()
          );
        }
      }
    }

    TEST_METHOD(shadowRaysEndAtTheShutter) {
      const auto light = spotLight(Disc, Disc);
      const auto point = Float4(static_cast<Float>(0.3), Zero<Float>(), static_cast<Float>(0.1), One<Float>());
      const auto patch = SpotLightPatch(light, point, OneY<Float4>());
      Float3 directions[Float3x8::SIZE_SOA];
      for (ASizeT lane = 0; lane < Float3x8::SIZE_SOA; ++lane) {
        directions[lane] = convert<Float3>(normalize3(
            Float4(static_cast<Float>(0.05) * static_cast<Float>(lane), One<Float>(), Zero<Float>(), Zero<Float>())
        ));
      }
      alignas(YMM_ALIGNMENT) Float distances[Float3x8::SIZE_SOA];
      store(patch.shutterDistances(Float3x8(directions)), distances);
      for (ASizeT lane = 0; lane < Float3x8::SIZE_SOA; ++lane) {
        const auto end = point + convert<Float4>(directions[lane]) * distances[lane];
        Assert::AreEqual(Two<Float>(), y(end), static_cast<Float>(1e-5), L"in the shutter's plane", LINE_INFO());
      }
    }

    TEST_METHOD(representativePointLiesOnThePart) {
      const auto light = spotLight(Rectangle, Rectangle);
      const auto point = OneW<Float4>();
      const auto patch = SpotLightPatch(light, point, OneY<Float4>());
      // straight up: the shutter's center; far to the side: the edge of the emitter's image, 0.8 times its size
      const auto center = patch.representativePoint(OneY<Float4>());
      Assert::AreEqual(
          Zero<Float>(), length3(center - Float4(Zero<Float>(), Two<Float>(), Zero<Float>(), Zero<Float>())),
          static_cast<Float>(1e-5), L"the center", LINE_INFO()
      );
      const auto edge = patch.representativePoint(
          normalize3(Float4(One<Float>(), static_cast<Float>(0.2), Zero<Float>(), Zero<Float>()))
      );
      const auto onShutter = edge - Float4(Zero<Float>(), Two<Float>(), Zero<Float>(), Zero<Float>());
      const auto reach = std::max(std::abs(dot3(onShutter, light.spot->tangentU)) / static_cast<Float>(0.16),
                                  std::abs(dot3(onShutter, light.spot->tangentV)) / static_cast<Float>(0.12));
      Assert::AreEqual(One<Float>(), reach, static_cast<Float>(1e-4), L"on the edge", LINE_INFO());
    }

    TEST_METHOD(containsThePointsOfThePart) {
      // from 2 below the shutter all of the rectangle emitter shows, its image 0.8 times its size: its points along the
      // tangents, 8 edges at a time also for a disc's 32 (rounding in or out of the circle by the polygon)
      const auto point = OneW<Float4>();
      const auto rectangle = SpotLightPatch(spotLight(Rectangle, Rectangle), point, OneY<Float4>());
      Assert::IsTrue(
          rectangle.contains(static_cast<Float>(0.15), static_cast<Float>(0.11)), L"inside, near a corner", LINE_INFO()
      );
      Assert::IsFalse(rectangle.contains(static_cast<Float>(0.17), Zero<Float>()), L"beyond u", LINE_INFO());
      Assert::IsFalse(rectangle.contains(Zero<Float>(), static_cast<Float>(-0.13)), L"beyond v", LINE_INFO());
      const auto disc = SpotLightPatch(spotLight(Disc, Disc), point, OneY<Float4>());
      Assert::AreEqual(ASizeT{SpotLightPatch::DiscEdges}, disc.vertexCount, L"the whole disc", LINE_INFO());
      Assert::IsTrue(disc.contains(Zero<Float>(), static_cast<Float>(0.15)), L"inside the disc", LINE_INFO());
      Assert::IsFalse(disc.contains(static_cast<Float>(0.12), static_cast<Float>(0.12)), L"outside it", LINE_INFO());
    }

    TEST_METHOD(throughALensTheEmitterShowsAsFromThePointsImage) {
      // a lens focusing the emitter 1.5 in front of the shutter: points out of focus before and beyond it, in focus,
      // on and off the axis, also where the horizon cuts
      const auto up = OneY<Float4>();
      for (const auto emitter : Shapes) {
        for (const auto shutter : Shapes) {
          auto light = spotLight(emitter, shutter);
          light.spot->lensPower = static_cast<Float>(1.0 / 0.5 + 1.0 / 1.5);
          for (const auto &point :
               {Float4(static_cast<Float>(0.1), static_cast<Float>(1.2), static_cast<Float>(0.05), One<Float>()),
                Float4(static_cast<Float>(0.2), Half<Float>(), static_cast<Float>(-0.1), One<Float>()),
                Float4(static_cast<Float>(0.35), NegativeOne<Float>(), static_cast<Float>(0.2), One<Float>()),
                Float4(Zero<Float>(), static_cast<Float>(-6), Zero<Float>(), One<Float>())}) {
            assertMatchesOpening(light, point, up, L"through the lens");
          }
          assertMatchesOpening(
              light, Float4(static_cast<Float>(0.25), Zero<Float>(), static_cast<Float>(0.1), One<Float>()),
              normalize3(Float4(One<Float>(), static_cast<Float>(0.3), Zero<Float>(), Zero<Float>())),
              L"the horizon cutting"
          );
        }
      }
    }

    TEST_METHOD(inFocusThePointSeesOnePointOfTheEmitterThroughTheWholeLens) {
      auto light = spotLight(Disc, Rectangle);
      light.spot->lensPower = static_cast<Float>(1.0 / 0.5 + 1.0 / 1.5);
      const auto up = OneY<Float4>();
      // 1.5 below the shutter, the image of the emitter's disc of radius 0.2 has the radius 0.6 there
      const auto inside =
          SpotLightPatch(light, Float4(static_cast<Float>(0.55), Half<Float>(), Zero<Float>(), One<Float>()), up);
      Assert::AreEqual(
          light.spot->shutterArea(), inside.area, static_cast<Float>(1e-3) * inside.area, L"the whole lens", LINE_INFO()
      );
      const auto outside =
          SpotLightPatch(light, Float4(static_cast<Float>(0.65), Half<Float>(), Zero<Float>(), One<Float>()), up);
      Assert::AreEqual(ASizeT{0}, outside.vertexCount, L"nothing beyond the sharp edge", LINE_INFO());
    }

    TEST_METHOD(aTiltedShutterShowsTheEmitterThroughItsTurnedOutline) {
      const auto up = OneY<Float4>();
      for (const auto emitter : Shapes) {
        for (const auto shutter : Shapes) {
          auto light = spotLight(emitter, shutter);
          // 20 degrees about u, -10 about v
          light.spot->shutterTilt = Float4(
              std::cos(static_cast<Float>(0.35)), std::sin(static_cast<Float>(0.35)),
              std::cos(static_cast<Float>(-0.17)), std::sin(static_cast<Float>(-0.17))
          );
          for (const auto &point :
               {OneW<Float4>(), Float4(static_cast<Float>(1.2), Zero<Float>(), static_cast<Float>(0.9), One<Float>()),
                Float4(static_cast<Float>(-0.4), One<Float>(), static_cast<Float>(0.3), One<Float>())}) {
            assertMatchesOpening(light, point, up, L"through the tilted shutter");
          }
          const auto patch = SpotLightPatch(
              light, Float4(static_cast<Float>(0.2), Zero<Float>(), static_cast<Float>(0.1), One<Float>()), up
          );
          Assert::AreEqual(
              Zero<Float>(), length3(patch.normal - light.spot->shutterNormal()), static_cast<Float>(1e-6),
              L"in its plane", LINE_INFO()
          );
        }
      }
    }

    TEST_METHOD(aTiltedLensShowsTheEmitterInItsTurnedPlaneOfFocus) {
      // the lens tilted with the shutter, about in focus at some of the points (the shutter clipped by the emitter's
      // edges), before and beyond the focus at others (the emitter's projected image), also where the horizon cuts
      const auto up = OneY<Float4>();
      for (const auto emitter : Shapes) {
        for (const auto shutter : Shapes) {
          auto light = spotLight(emitter, shutter);
          light.spot->shutterTilt = Float4(
              std::cos(static_cast<Float>(0.35)), std::sin(static_cast<Float>(0.35)),
              std::cos(static_cast<Float>(-0.17)), std::sin(static_cast<Float>(-0.17))
          );
          light.spot->lensPower =
              static_cast<Float>(1.0 / 0.5 + 1.0 / 1.5) / dot3(light.spot->shutterNormal(), light.spot->axis);
          for (const auto &point :
               {Float4(static_cast<Float>(0.1), static_cast<Float>(1.2), static_cast<Float>(0.05), One<Float>()),
                Float4(static_cast<Float>(0.2), Half<Float>(), static_cast<Float>(-0.1), One<Float>()),
                Float4(Zero<Float>(), Half<Float>(), Zero<Float>(), One<Float>()),
                Float4(static_cast<Float>(-0.2), static_cast<Float>(0.4), static_cast<Float>(0.2), One<Float>()),
                Float4(static_cast<Float>(0.35), NegativeOne<Float>(), static_cast<Float>(0.2), One<Float>()),
                Float4(Zero<Float>(), static_cast<Float>(-6), Zero<Float>(), One<Float>())}) {
            assertMatchesOpening(light, point, up, L"through the tilted lens");
          }
          assertMatchesOpening(
              light, Float4(static_cast<Float>(0.25), Zero<Float>(), static_cast<Float>(0.1), One<Float>()),
              normalize3(Float4(One<Float>(), static_cast<Float>(0.3), Zero<Float>(), Zero<Float>())),
              L"the horizon cutting"
          );
        }
      }
    }

    TEST_METHOD(barnDoorsClipTheBeamByTheirOpening) {
      const auto up = OneY<Float4>();
      for (const auto emitter : Shapes) {
        for (const auto shutter : Shapes) {
          auto light = spotLight(emitter, shutter);
          light.spot->barnDoorHalfSize =
              Float4(static_cast<Float>(0.25), static_cast<Float>(0.1), Zero<Float>(), Zero<Float>());
          light.spot->barnDoorDistance = static_cast<Float>(0.4);
          for (const auto &point :
               {OneW<Float4>(), Float4(static_cast<Float>(0.3), Zero<Float>(), static_cast<Float>(0.1), One<Float>()),
                Float4(static_cast<Float>(-0.2), One<Float>(), static_cast<Float>(0.1), One<Float>())}) {
            assertMatchesOpening(light, point, up, L"through the barn doors");
          }
          // between the flaps (0.2 below the shutter, within their reach) and beside them
          const auto between =
              SpotLightPatch(light, Float4(Zero<Float>(), static_cast<Float>(1.8), Zero<Float>(), One<Float>()), up);
          Assert::IsTrue(between.vertexCount > ASizeT{0}, L"between the flaps", LINE_INFO());
          const auto beside =
              SpotLightPatch(light, Float4(Zero<Float>(), static_cast<Float>(1.8), Half<Float>(), One<Float>()), up);
          Assert::AreEqual(ASizeT{0}, beside.vertexCount, L"beside them", LINE_INFO());
        }
      }
    }
  };
}
