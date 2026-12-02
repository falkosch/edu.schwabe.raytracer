#include "raytracing_tests.h"

#include <raytracing/shading/LightInfo.h>
#include <raytracing/shading/ShapeLightGeometry.h>
#include <raytracing/shading/SpotLightPatch.h>

#include <cmath>
#include <numbers>

namespace raytracer::test {
  TEST_CLASS(ShapeLightGeometryTest) {
    // A tube of radius 0.1 along x, 1 long, around (0, 2, 0)
    static LightInfo tubeLight() {
      LightInfo light{};
      light.position = Float4(0.0f, 2.0f, 0.0f, 1.0f);
      ShapeLightGeometry shape{};
      shape.kind = ShapeLightKind::Tube;
      shape.axis = OneX<Float4>();
      shape.tangentU = OneZ<Float4>();
      shape.tangentV = cross3(shape.axis, shape.tangentU);
      shape.radius = 0.1f;
      shape.halfLength = 0.5f;
      light.shape = shape;
      return light;
    }

    // A disc of radius 0.3 around (0, 2, 0) facing down
    static LightInfo discLight(const bool twoSided = false) {
      LightInfo light{};
      light.position = Float4(0.0f, 2.0f, 0.0f, 1.0f);
      ShapeLightGeometry shape{};
      shape.radius = 0.3f;
      shape.twoSided = twoSided;
      light.shape = shape;
      return light;
    }

    static void components(const Float4 &value, double (&out)[3]) {
      out[0] = static_cast<double>(x(value));
      out[1] = static_cast<double>(y(value));
      out[2] = static_cast<double>(z(value));
    }

    static double dot(const double (&a)[3], const double (&b)[3]) {
      return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
    }

    // The projected solid angle of the shape's surface seen from the point (normal n): its cells (the tube's side by
    // angle and length, its caps and the disc by radius and angle) whose surface faces the point and lies above its
    // horizon, the cosines per squared distance; a convex shape doesn't hide its own parts that face the point
    static double reference(const LightInfo &light, const Float4 &point, const Float4 &normal) {
      const auto &shape = *light.shape;
      double axis[3], tu[3], tv[3], n[3], center[3];
      components(shape.axis, axis);
      components(shape.tangentU, tu);
      components(shape.tangentV, tv);
      components(normal, n);
      components(light.position - point, center);
      const auto r = static_cast<double>(shape.radius);
      const auto h = static_cast<double>(shape.halfLength);
      auto sum = 0.0;
      const auto add = [&](const double (&at)[3], const double (&surface)[3], const double area, const bool twoSided) {
        const auto distanceSquared = dot(at, at);
        const auto distance = std::sqrt(distanceSquared);
        auto facing = -dot(at, surface) / distance;
        if (twoSided) {
          facing = std::abs(facing);
        }
        const auto cosine = dot(at, n) / distance;
        if (facing > 0.0 && cosine > 0.0) {
          sum += facing * cosine / distanceSquared * area;
        }
      };
      constexpr int Rings = 300;
      constexpr int Sectors = 600;
      const auto disc = [&](const double offset, const double sign, const bool twoSided) {
        for (int i = 0; i < Rings; ++i) {
          const auto inner = r * i / Rings;
          const auto outer = r * (i + 1) / Rings;
          const auto rr = 0.5 * (inner + outer);
          const auto area = std::numbers::pi * (outer * outer - inner * inner) / Sectors;
          for (int j = 0; j < Sectors; ++j) {
            const auto angle = 2.0 * std::numbers::pi * (j + 0.5) / Sectors;
            double at[3], surface[3];
            for (int k = 0; k < 3; ++k) {
              at[k] = center[k] + axis[k] * offset + rr * (std::cos(angle) * tu[k] + std::sin(angle) * tv[k]);
              surface[k] = axis[k] * sign;
            }
            add(at, surface, area, twoSided);
          }
        }
      };
      if (shape.kind == ShapeLightKind::Disc) {
        disc(0.0, 1.0, shape.twoSided);
        return sum;
      }
      disc(h, 1.0, false);
      disc(-h, -1.0, false);
      constexpr int Lengths = 600;
      for (int i = 0; i < Lengths; ++i) {
        const auto along = -h + 2.0 * h * (i + 0.5) / Lengths;
        for (int j = 0; j < Sectors; ++j) {
          const auto angle = 2.0 * std::numbers::pi * (j + 0.5) / Sectors;
          double at[3], surface[3];
          for (int k = 0; k < 3; ++k) {
            surface[k] = std::cos(angle) * tu[k] + std::sin(angle) * tv[k];
            at[k] = center[k] + axis[k] * along + r * surface[k];
          }
          add(at, surface, 2.0 * h / Lengths * 2.0 * std::numbers::pi * r / Sectors, false);
        }
      }
      return sum;
    }

    static void assertMatches(const LightInfo &light, const Float4 &point, const Float4 &normal, const wchar_t *what) {
      const auto patch = SpotLightPatch(light, point, normal);
      const auto expected = reference(light, point, normal);
      Assert::IsTrue(expected > 0.0, L"the reference sees the shape", LINE_INFO());
      Assert::AreEqual(expected, static_cast<double>(patch.projectedSolidAngle), 0.01 * expected, what, LINE_INFO());
    }

  public:
    TEST_METHOD(aDiscLightsAsItsPolygon) {
      const auto up = OneY<Float4>();
      for (const auto &point : {Float4(0.0f, 0.0f, 0.0f, 1.0f), Float4(1.2f, 0.5f, -0.4f, 1.0f)}) {
        assertMatches(discLight(), point, up, L"below it");
      }
      assertMatches(discLight(), Float4(0.0f, 1.0f, 0.0f, 1.0f), normalize3(Float4(1.0f, 0.2f, 0.0f, 0.0f)),
                    L"the horizon cutting");
      // above it: a one-sided disc shows nothing there, a two-sided one its other side
      Assert::AreEqual(0.0f, SpotLightPatch(discLight(), Float4(0.0f, 3.0f, 0.0f, 1.0f), -up).totalArea, 0.0f,
                       L"behind it", LINE_INFO());
      assertMatches(discLight(true), Float4(0.2f, 3.0f, 0.1f, 1.0f), -up, L"its back");
    }

    TEST_METHOD(aTubeLightsAsItsSilhouette) {
      const auto up = OneY<Float4>();
      // below it, obliquely, near it, beyond a cap (its end and its side both show), along its axis beyond a cap (only
      // the cap)
      assertMatches(tubeLight(), Float4(0.0f, 0.0f, 0.0f, 1.0f), up, L"below it");
      assertMatches(tubeLight(), Float4(0.4f, 1.0f, 0.6f, 1.0f), normalize3(Float4(0.0f, 1.0f, -0.5f, 0.0f)),
                    L"obliquely");
      assertMatches(tubeLight(), Float4(0.2f, 1.7f, 0.0f, 1.0f), up, L"near it");
      assertMatches(tubeLight(), Float4(1.5f, 1.2f, 0.3f, 1.0f), normalize3(Float4(-1.0f, 1.0f, 0.0f, 0.0f)),
                    L"beyond a cap");
      assertMatches(tubeLight(), Float4(1.5f, 2.02f, 0.03f, 1.0f), -OneX<Float4>(), L"along its axis");
    }

    TEST_METHOD(shadowRaysEndWhereTheyEnterTheTube) {
      const auto light = tubeLight();
      const auto point = Float4(0.1f, 0.0f, 0.2f, 1.0f);
      const auto patch = SpotLightPatch(light, point, OneY<Float4>());
      Float8 xiX, xiY;
      alignas(YMM_ALIGNMENT) Float lanesX[Float8::SIZE] = {0.1f, 0.3f, 0.5f, 0.7f, 0.9f, 0.2f, 0.6f, 0.95f};
      alignas(YMM_ALIGNMENT) Float lanesY[Float8::SIZE] = {0.5f, 0.2f, 0.8f, 0.4f, 0.6f, 0.9f, 0.1f, 0.3f};
      xiX = Float8(lanesX);
      xiY = Float8(lanesY);
      const auto toPoints = patch.samplePoints(xiX, xiY);
      const auto directions = normalize(toPoints);
      alignas(YMM_ALIGNMENT) Float distances[Float8::SIZE];
      store(patch.shutterDistances(directions), distances);
      Float3 lanes[Float3x8::SIZE_SOA];
      store(directions, lanes);
      for (ASizeT lane = 0; lane < Float8::SIZE; ++lane) {
        const auto end = point + convert<Float4>(lanes[lane]) * distances[lane] - light.position;
        // on the tube's surface: its distance from the axis (x) the radius (beside it where a ray grazes it)
        const auto across = std::sqrt(sqr(y(end)) + sqr(z(end)));
        Assert::AreEqual(0.1f, across, 1e-3f, L"on its side", LINE_INFO());
      }
    }

    TEST_METHOD(itGlowsOnItsSurfaceTowardsTheRay) {
      const auto tube = *tubeLight().shape;
      Assert::IsTrue(tube.glowsAt(Float4(0.2f, -0.1f, 0.0f, 0.0f), OneY<Float4>(), 1e-4f), L"its side", LINE_INFO());
      Assert::IsTrue(tube.glowsAt(Float4(0.5f, 0.03f, 0.04f, 0.0f), -OneX<Float4>(), 1e-4f), L"its cap", LINE_INFO());
      Assert::IsFalse(tube.glowsAt(Float4(0.2f, -0.2f, 0.0f, 0.0f), OneY<Float4>(), 1e-4f), L"beside it", LINE_INFO());
      const auto disc = *discLight().shape;
      Assert::IsTrue(disc.glowsAt(Float4(0.1f, 0.0f, 0.1f, 0.0f), OneY<Float4>(), 1e-4f), L"from below", LINE_INFO());
      Assert::IsFalse(disc.glowsAt(Float4(0.1f, 0.0f, 0.1f, 0.0f), -OneY<Float4>(), 1e-4f), L"from above",
                      LINE_INFO());
      Assert::AreEqual(std::numbers::pi_v<Float> * 0.09f, disc.emittingArea(), 1e-6f, L"one side's area", LINE_INFO());
      Assert::AreEqual(2.0f * std::numbers::pi_v<Float> * 0.1f * 1.1f, tube.emittingArea(), 1e-5f, L"side and caps",
                       LINE_INFO());
    }
  };
}
