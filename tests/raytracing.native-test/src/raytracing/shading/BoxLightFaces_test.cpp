#include "raytracing_tests.h"

#include <raytracing/common/float_array.h>
#include <raytracing/shading/BoxLightFaces.h>
#include <raytracing/shading/LightInfo.h>

#include <array>
#include <cmath>

namespace raytracer::test {
  TEST_CLASS(BoxLightFacesTest) {
    using Vector = std::array<double, 3>;

    static Vector toVector(const Float4 &v) {
      return {x(v), y(v), z(v)};
    }

    static double dot(const Vector &a, const Vector &b) {
      return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
    }

    // The irradiance per radiance at a point under the corner of a parallel rectangle (width x depth) at the height:
    // pi times the form factor of a differential area to the rectangle (Howell's catalog of configuration factors)
    static double cornerIrradiance(const double width, const double depth, const double height) {
      const auto X = width / height;
      const auto Y = depth / height;
      const auto sx = std::sqrt(1.0 + X * X);
      const auto sy = std::sqrt(1.0 + Y * Y);
      return 0.5 * (X / sx * std::atan(Y / sx) + Y / sy * std::atan(X / sy));
    }

    // A rectangle light in the plane y = y(center) of the half sizes in x and z, emitting from both sides
    static LightInfo rectangle(const Float4 &center, const Float halfWidth, const Float halfDepth) {
      LightInfo light;
      light.position = center;
      light.halfExtents = Float4(halfWidth, Zero<Float>(), halfDepth, Zero<Float>());
      return light;
    }

    // A box light of the half extents around the center, rotated by the angles in degrees about z, y and x
    static LightInfo rotatedBox(const Float4 &center, const Float4 &halfExtents, const Float4 &degrees) {
      LightInfo light;
      light.position = center;
      light.halfExtents = halfExtents;
      light.orientation = rotate(
          rotate(rotate(Identity<MFloat4x4>(), z(degrees), OneZ<Float4>()), y(degrees), OneY<Float4>()), x(degrees),
          OneX<Float4>()
      );
      return light;
    }

    // The irradiance per radiance at the origin from the light's emitting faces that face it, by the midpoint rule over
    // n x n cells per face: the cosines at both ends over the squared distance, nothing below the horizon
    static double integratedIrradiance(const LightInfo &light, const Float4 &normal, const int n) {
      const Vector axes[3] = {
          toVector(light.orientation * OneX<Float4>()), toVector(light.orientation * OneY<Float4>()),
          toVector(light.orientation * OneZ<Float4>())
      };
      const auto halfExtents = toVector(light.halfExtents);
      const auto position = toVector(light.position);
      const auto N = toVector(normal);
      auto sum = 0.0;
      for (auto axis = 0; axis < 3; ++axis) {
        for (const auto side : {-1.0, 1.0}) {
          const auto u = (axis + 1) % 3;
          const auto v = (axis + 2) % 3;
          Vector faceNormal{}, center{};
          for (auto i = 0; i < 3; ++i) {
            faceNormal[i] = side * axes[axis][i];
            center[i] = position[i] + faceNormal[i] * halfExtents[axis];
          }
          if (!(light.emittingFaces & LightInfo::faceBit(axis, side > 0.0)) || dot(center, faceNormal) >= 0.0) {
            continue;
          }
          const auto cellArea = 4.0 * halfExtents[u] * halfExtents[v] / (static_cast<double>(n) * n);
          for (auto i = 0; i < n; ++i) {
            const auto s = halfExtents[u] * (-1.0 + (2.0 * i + 1.0) / n);
            for (auto j = 0; j < n; ++j) {
              const auto t = halfExtents[v] * (-1.0 + (2.0 * j + 1.0) / n);
              Vector point{};
              for (auto k = 0; k < 3; ++k) {
                point[k] = center[k] + axes[u][k] * s + axes[v][k] * t;
              }
              const auto distanceSquared = dot(point, point);
              const auto distance = std::sqrt(distanceSquared);
              const auto cosine = dot(N, point) / distance;
              if (cosine > 0.0) {
                sum += cosine * -dot(faceNormal, point) / distance / distanceSquared * cellArea;
              }
            }
          }
        }
      }
      return sum;
    }

    static void
    assertRelative(const double expected, const double actual, const double tolerance, const wchar_t *message) {
      Assert::AreEqual(expected, actual, tolerance * expected, message, LINE_INFO());
    }

    static const Float4 &up() {
      static const Float4 value(OneY<Float4>());
      return value;
    }

  public:
    TEST_METHOD(squareAboveMatchesTheFormFactor) {
      const BoxLightFaces faces(
          rectangle(Float4(Zero<Float>(), One<Float>(), Zero<Float>(), One<Float>()), Half<Float>(), Half<Float>()),
          Float4(0, 0, 0, 1), up()
      );
      Assert::AreEqual(ASizeT{1}, faces.faceCount, L"only the lower side faces the point", LINE_INFO());
      assertRelative(4.0 * cornerIrradiance(0.5, 0.5, 1.0), faces.projectedSolidAngle, 1e-5, L"four corners");
      assertRelative(1.0, faces.area, 1e-6, L"the whole square");
    }

    TEST_METHOD(rectangleUnderItsCornerMatchesTheFormFactor) {
      const BoxLightFaces faces(
          rectangle(
              Float4(static_cast<Float>(0.4), static_cast<Float>(0.7), static_cast<Float>(0.25), One<Float>()),
              static_cast<Float>(0.4), static_cast<Float>(0.25)
          ),
          Float4(0, 0, 0, 1), up()
      );
      assertRelative(cornerIrradiance(0.8, 0.5, 0.7), faces.projectedSolidAngle, 1e-5, L"the point under a corner");
    }

    TEST_METHOD(formFactorReachesItsLimits) {
      const BoxLightFaces small(
          rectangle(
              Float4(Zero<Float>(), One<Float>(), Zero<Float>(), One<Float>()), static_cast<Float>(0.005),
              static_cast<Float>(0.005)
          ),
          Float4(0, 0, 0, 1), up()
      );
      assertRelative(1e-4, small.projectedSolidAngle, 1e-3, L"a small light: its area over the squared distance");
      const BoxLightFaces huge(
          rectangle(
              Float4(Zero<Float>(), One<Float>(), Zero<Float>(), One<Float>()), static_cast<Float>(1e3),
              static_cast<Float>(1e3)
          ),
          Float4(0, 0, 0, 1), up()
      );
      assertRelative(Pi<Float>(), huge.projectedSolidAngle, 1e-3, L"a huge light covers the hemisphere: pi");
    }

    TEST_METHOD(tinyFacesLightAsTheirFarField) {
      // squares from a hundredth to a millionth of their distance across, seen from a point whose normal leans: their
      // area times the cosines per squared distance, in double, without rounding noise
      const auto point = Float4(static_cast<Float>(0.3), Zero<Float>(), static_cast<Float>(0.1), One<Float>());
      const auto normal = normalize3(Float4(Half<Float>(), One<Float>(), static_cast<Float>(0.2), Zero<Float>()));
      for (const auto halfSize : floatArray({0.01, 1e-3, 1e-4, 1e-6})) {
        const auto light = rectangle(
            Float4(Zero<Float>(), Two<Float>(), Zero<Float>(), One<Float>()), halfSize,
            static_cast<Float>(0.7) * halfSize
        );
        const auto faces = BoxLightFaces(light, point, normal);
        const auto toCenter = toVector(light.position - point);
        const auto distanceSquared = dot(toCenter, toCenter);
        const auto distance = std::sqrt(distanceSquared);
        const auto area = 4.0 * static_cast<double>(halfSize) * static_cast<double>(static_cast<Float>(0.7) * halfSize);
        const auto expected = area * dot(toCenter, toVector(normal)) / distance * (toCenter[1] / distance)
            / distanceSquared;
        Assert::AreEqual(expected, static_cast<double>(faces.projectedSolidAngle), 1e-3 * expected, L"the far field",
                         LINE_INFO());
      }
    }

    TEST_METHOD(farFieldAndContourIntegralMeet) {
      // just below and just above the size where the far field takes over (a hundredth of the distance across the
      // half diagonal): the irradiance per area hardly differs
      const auto point = Float4(static_cast<Float>(0.3), Zero<Float>(), static_cast<Float>(0.1), One<Float>());
      const auto normal = normalize3(Float4(Half<Float>(), One<Float>(), static_cast<Float>(0.2), Zero<Float>()));
      const auto center = Float4(Zero<Float>(), Two<Float>(), Zero<Float>(), One<Float>());
      const auto distance = static_cast<double>(length3(center - point));
      const auto perArea = [&](const double reach) {
        const auto halfSize = static_cast<Float>(reach * distance / std::sqrt(2.0));
        const auto faces = BoxLightFaces(rectangle(center, halfSize, halfSize), point, normal);
        return static_cast<double>(faces.projectedSolidAngle) / static_cast<double>(faces.area);
      };
      const auto below = perArea(0.0099);
      const auto above = perArea(0.0101);
      Assert::AreEqual(below, above, 1e-3 * below, L"continuous", LINE_INFO());
    }

    TEST_METHOD(horizonClipsTheLight) {
      // the horizon x = -0.1 y crosses the light at y = 1
      const auto light = rectangle(
          Float4(static_cast<Float>(0.3), One<Float>(), static_cast<Float>(0.2), One<Float>()), Half<Float>(),
          static_cast<Float>(0.4)
      );
      const auto normal = normalize3(Float4(One<Float>(), static_cast<Float>(0.1), Zero<Float>(), Zero<Float>()));
      const BoxLightFaces faces(light, Float4(0, 0, 0, 1), normal);
      Assert::AreEqual(ASizeT{4}, faces.faces[0].vertexCount, L"the horizon cuts off one side", LINE_INFO());
      assertRelative(0.9 * 0.8, faces.area, 1e-5, L"the part above the horizon");
      assertRelative(integratedIrradiance(light, normal, 1000), faces.projectedSolidAngle, 1e-3, L"integrated");
    }

    TEST_METHOD(horizonCutsACornerOff) {
      // the horizon x + z = -0.1 y cuts the corner at x = -0.2, z = -0.2
      const auto light = rectangle(
          Float4(static_cast<Float>(0.3), One<Float>(), static_cast<Float>(0.2), One<Float>()), Half<Float>(),
          static_cast<Float>(0.4)
      );
      const auto normal = normalize3(Float4(One<Float>(), static_cast<Float>(0.1), One<Float>(), Zero<Float>()));
      const BoxLightFaces faces(light, Float4(0, 0, 0, 1), normal);
      Assert::AreEqual(ASizeT{5}, faces.faces[0].vertexCount, L"a pentagon", LINE_INFO());
      assertRelative(integratedIrradiance(light, normal, 1000), faces.projectedSolidAngle, 1e-3, L"integrated");
    }

    TEST_METHOD(rotatedBoxShowsThreeFaces) {
      const auto light = rotatedBox(
          Float4(One<Float>(), OneHalf<Float>(), NegativeOne<Float>(), One<Float>()),
          Float4(static_cast<Float>(0.2), static_cast<Float>(0.1), static_cast<Float>(0.3), Zero<Float>()),
          Float4(static_cast<Float>(30), static_cast<Float>(40), static_cast<Float>(10), Zero<Float>())
      );
      const auto normal =
          normalize3(Float4(static_cast<Float>(0.2), One<Float>(), static_cast<Float>(0.1), Zero<Float>()));
      const BoxLightFaces faces(light, Float4(0, 0, 0, 1), normal);
      Assert::AreEqual(ASizeT{3}, faces.faceCount, L"a face along each axis", LINE_INFO());
      assertRelative(integratedIrradiance(light, normal, 1000), faces.projectedSolidAngle, 1e-3, L"integrated");
    }

    TEST_METHOD(onlyEmittingFacesLight) {
      // a ceiling light 1 cm thick that emits from its bottom face only, and a point beside it within its thickness
      auto light = rotatedBox(
          Float4(Zero<Float>(), static_cast<Float>(0.994), Zero<Float>(), One<Float>()),
          Float4(static_cast<Float>(0.25), static_cast<Float>(0.005), static_cast<Float>(0.2), Zero<Float>()),
          Zero<Float4>()
      );
      light.emittingFaces = LightInfo::faceBit(1, false);
      const auto down = Float4(Zero<Float>(), NegativeOne<Float>(), Zero<Float>(), Zero<Float>());
      const BoxLightFaces ceiling(
          light, Float4(Half<Float>(), static_cast<Float>(0.995), Zero<Float>(), One<Float>()), down
      );
      Assert::AreEqual(ASizeT{0}, ceiling.faceCount, L"the ceiling beside it sees only a dark side face", LINE_INFO());

      const BoxLightFaces floor(light, Float4(Zero<Float>(), NegativeOne<Float>(), Zero<Float>(), One<Float>()), up());
      Assert::AreEqual(ASizeT{1}, floor.faceCount, L"the floor sees the bottom face", LINE_INFO());
      assertRelative(4.0 * cornerIrradiance(0.25, 0.2, 1.989), floor.projectedSolidAngle, 1e-4, L"the bottom face");

      light.emittingFaces = LightInfo::AllFaces;
      const BoxLightFaces glowing(
          light, Float4(Half<Float>(), static_cast<Float>(0.995), Zero<Float>(), One<Float>()), down
      );
      Assert::AreEqual(ASizeT{1}, glowing.faceCount, L"all faces emitting: the side face", LINE_INFO());
      Assert::IsTrue(glowing.projectedSolidAngle > Zero<Float>(), L"lights the ceiling", LINE_INFO());
    }

    TEST_METHOD(samplePointsSpreadEvenlyOverTheArea) {
      const auto light = rotatedBox(
          Float4(One<Float>(), OneHalf<Float>(), NegativeOne<Float>(), One<Float>()),
          Float4(static_cast<Float>(0.2), static_cast<Float>(0.1), static_cast<Float>(0.3), Zero<Float>()),
          Float4(static_cast<Float>(30), static_cast<Float>(40), static_cast<Float>(10), Zero<Float>())
      );
      const auto normal =
          normalize3(Float4(static_cast<Float>(0.2), One<Float>(), static_cast<Float>(0.1), Zero<Float>()));
      const BoxLightFaces faces(light, Float4(0, 0, 0, 1), normal);

      // the irradiance estimated from area-uniform points
      constexpr ASizeT Samples = 4096;
      auto sum = 0.0;
      for (ASizeT i = 0; i < Samples; ++i) {
        ASizeT face = 99;
        const auto point = faces.samplePoint(sequencePoint2D(0u, i), face);
        Assert::IsTrue(face < faces.faceCount, L"a visible face", LINE_INFO());
        const auto &f = faces.faces[face];
        const auto offset = point - f.center;
        Assert::AreEqual(
            Zero<Float>(), dot3(offset, f.normal), static_cast<Float>(1e-5), L"in the face's plane", LINE_INFO()
        );
        Assert::IsTrue(
            vectorization::abs(dot3(offset, f.tangentU)) <= dot3(f.tangentU, f.tangentU) * static_cast<Float>(1.0001)
                && vectorization::abs(dot3(offset, f.tangentV))
                       <= dot3(f.tangentV, f.tangentV) * static_cast<Float>(1.0001),
            L"on the face", LINE_INFO()
        );
        Assert::IsTrue(dot3(point, normal) >= static_cast<Float>(-1e-6), L"above the horizon", LINE_INFO());
        const auto distanceSquared = static_cast<double>(dot3(point, point));
        const auto distance = std::sqrt(distanceSquared);
        sum += dot3(normal, point) * -dot3(f.normal, point) / (distance * distance * distanceSquared);
      }
      assertRelative(faces.projectedSolidAngle, sum * faces.area / Samples, 1e-2, L"the mean matches the irradiance");
    }

    TEST_METHOD(nearestPointIsTheClosestPointOfTheFaces) {
      const auto light = rectangle(
          Float4(Zero<Float>(), Two<Float>(), Zero<Float>(), One<Float>()), Half<Float>(), static_cast<Float>(0.4)
      );
      ASizeT face = 99;
      const BoxLightFaces below(
          light, Float4(static_cast<Float>(0.1), Zero<Float>(), static_cast<Float>(0.2), One<Float>()), up()
      );
      const auto straightUp = below.nearestPoint(face);
      Assert::AreEqual(ASizeT{0}, face, L"the only face", LINE_INFO());
      Assert::AreEqual(
          Zero<Float>(), length3(straightUp - Float4(Zero<Float>(), Two<Float>(), Zero<Float>(), Zero<Float>())),
          static_cast<Float>(1e-6), L"right above", LINE_INFO()
      );

      const BoxLightFaces beside(light, Float4(Two<Float>(), Zero<Float>(), NegativeOne<Float>(), One<Float>()), up());
      const auto corner = beside.nearestPoint(face);
      Assert::AreEqual(
          Zero<Float>(),
          length3(corner - Float4(-OneHalf<Float>(), Two<Float>(), static_cast<Float>(0.6), Zero<Float>())),
          static_cast<Float>(1e-6), L"the corner", LINE_INFO()
      );
    }

    TEST_METHOD(nearestPointOfClippedFacesIsNoFartherThanTheirSamples) {
      // a box seen from a point off three of its faces under a tilted horizon, which clips them: polygons of three to
      // five corners, the nearest point on an edge or a corner of one
      LightInfo light;
      light.position = Float4(Zero<Float>(), Two<Float>(), Zero<Float>(), One<Float>());
      light.halfExtents = Float4(Half<Float>(), static_cast<Float>(0.25), static_cast<Float>(0.75), Zero<Float>());
      const auto normal =
          normalize3(Float4(static_cast<Float>(-0.6), static_cast<Float>(0.3), static_cast<Float>(0.2), Zero<Float>()));
      const BoxLightFaces faces(light, Float4(Two<Float>(), One<Float>(), OneHalf<Float>(), One<Float>()), normal);
      Assert::IsTrue(faces.faceCount > 1, L"several faces", LINE_INFO());
      ASizeT face = 99;
      const auto nearest = faces.nearestPoint(face);
      Assert::IsTrue(face < faces.faceCount, L"one of the faces", LINE_INFO());
      const auto &f = faces.faces[face];
      Assert::AreEqual(
          Zero<Float>(), dot3(nearest - f.center, f.normal), static_cast<Float>(1e-5), L"in its face's plane",
          LINE_INFO()
      );
      Assert::IsTrue(dot3(nearest, normal) >= static_cast<Float>(-1e-5), L"above the horizon", LINE_INFO());
      const auto offset = sequenceOffset2D(7u);
      auto closestSample = std::numeric_limits<Float>::max();
      for (ASizeT i = 0; i < 4096; ++i) {
        ASizeT sampleFace;
        closestSample = min(closestSample, length3(faces.samplePoint(sequencePoint2D(offset, i), sampleFace)));
      }
      Assert::IsTrue(length3(nearest) <= closestSample, L"no sample is closer", LINE_INFO());
      Assert::IsTrue(
          closestSample <= length3(nearest) * static_cast<Float>(1.05), L"and the samples come close to it", LINE_INFO()
      );
    }

    TEST_METHOD(representativePointFollowsTheReflection) {
      const auto light = rectangle(
          Float4(Zero<Float>(), Two<Float>(), Zero<Float>(), One<Float>()), Half<Float>(), static_cast<Float>(0.4)
      );
      const BoxLightFaces faces(light, Float4(0, 0, 0, 1), up());
      const auto hit = faces.representativePoint(
          0, normalize3(Float4(static_cast<Float>(0.1), One<Float>(), static_cast<Float>(0.05), Zero<Float>()))
      );
      Assert::AreEqual(
          Zero<Float>(),
          length3(hit - Float4(static_cast<Float>(0.2), Two<Float>(), static_cast<Float>(0.1), Zero<Float>())),
          static_cast<Float>(1e-5), L"where the ray meets it", LINE_INFO()
      );
      const auto edge =
          faces.representativePoint(0, normalize3(Float4(One<Float>(), One<Float>(), Zero<Float>(), Zero<Float>())));
      Assert::AreEqual(
          Zero<Float>(), length3(edge - Float4(Half<Float>(), Two<Float>(), Zero<Float>(), Zero<Float>())),
          static_cast<Float>(1e-5), L"clamped to its edge", LINE_INFO()
      );
      const auto away = faces.representativePoint(
          0, normalize3(Float4(One<Float>(), static_cast<Float>(-0.2), Zero<Float>(), Zero<Float>()))
      );
      Assert::AreEqual(
          Zero<Float>(), length3(away - Float4(Half<Float>(), Two<Float>(), Zero<Float>(), Zero<Float>())),
          static_cast<Float>(1e-5), L"the edge it heads for", LINE_INFO()
      );
    }

    TEST_METHOD(lanePointsMatchTheSingleOnes) {
      // a box seen from a point off three of its faces, so that the samples spread over several faces
      LightInfo light;
      light.position = Float4(Zero<Float>(), Two<Float>(), Zero<Float>(), One<Float>());
      light.halfExtents = Float4(Half<Float>(), static_cast<Float>(0.25), static_cast<Float>(0.75), Zero<Float>());
      const BoxLightFaces faces(
          light, Float4(Two<Float>(), Zero<Float>(), OneHalf<Float>(), One<Float>()), OneY<Float4>()
      );
      Assert::IsTrue(faces.faceCount > 1, L"several faces", LINE_INFO());
      const auto offset = sequenceOffset2D(5u);
      for (ASizeT first = 0; first < 64; first += 8) {
        Float8 xiX, xiY;
        sequencePoints2D(offset, first, xiX, xiY);
        Float3x8 faceNormals;
        const auto pointLanes = faces.samplePoints(xiX, xiY, faceNormals);
        Float3 pointsLanes[Float3x8::SIZE_SOA];
        store(pointLanes, pointsLanes);
        Float4 points[Float3x8::SIZE_SOA];
        for (ASizeT lane = 0; lane < Float3x8::SIZE_SOA; ++lane) {
          points[lane] = convert<Float4>(pointsLanes[lane]);
        }
        Float3 normalsLanes[Float3x8::SIZE_SOA];
        store(faceNormals, normalsLanes);
        Float4 normals[Float3x8::SIZE_SOA];
        for (ASizeT lane = 0; lane < Float3x8::SIZE_SOA; ++lane) {
          normals[lane] = convert<Float4>(normalsLanes[lane]);
        }
        for (ASizeT lane = 0; lane < 8; ++lane) {
          ASizeT face;
          const auto expected = faces.samplePoint(sequencePoint2D(offset, first + lane), face);
          Assert::AreEqual(
              Zero<Float>(), length3(points[lane] - expected), static_cast<Float>(1e-5), L"point", LINE_INFO()
          );
          Assert::AreEqual(
              Zero<Float>(), length3(normals[lane] - faces.faces[face].normal), static_cast<Float>(1e-6), L"its face",
              LINE_INFO()
          );
        }
      }
    }
  };
}
