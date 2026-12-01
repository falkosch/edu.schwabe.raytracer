#include "raytracing_tests.h"

#include <raytracing/geometry/SceneIntersection.h>
#include <raytracing/scene/Scene.h>
#include <raytracing/shading/LightInfo.h>
#include <raytracing/shading/PointLightLanes.h>
#include <raytracing/shading/SpectralContext.h>
#include <raytracing/shading/spectral/wavelengths.h>

#include <cmath>

namespace raytracer::test {
  TEST_CLASS(PointLightLanesTest) {
    static constexpr Float Cutoff = 1e-3f;

    // 11 lights, more than a block: plain point lights around the origin above the floor, and among them a sphere
    // light (index 2), a directional light (5), a box light (9), a point light below the floor (3) and one too far
    // away to light above the cutoff (7)
    static void addLights(Scene &scene) {
      for (auto i = 0; i < 11; ++i) {
        auto light = std::make_unique<LightInfo>();
        const auto angle = 0.7f * static_cast<Float>(i);
        light->position =
            Float4(1.5f * std::cos(angle), 1.0f + 0.2f * static_cast<Float>(i), 1.5f * std::sin(angle), 1.0f);
        light->emittance = RGBS(1.0f + 0.1f * static_cast<Float>(i), 1.0f, 0.5f);
        if (i == 2) {
          light->radius = 0.25f;
        } else if (i == 3) {
          light->position = Float4(0.5f, -2.0f, 0.5f, 1.0f);
        } else if (i == 5) {
          light->direction = Float4(0.0f, 1.0f, 0.0f, 0.0f);
        } else if (i == 7) {
          light->position = Float4(0.0f, 500.0f, 0.0f, 1.0f);
        } else if (i == 9) {
          light->halfExtents = Float4(0.5f, 0.0f, 0.5f, 0.0f);
        }
        scene.getLights().push_back(std::move(light));
      }
    }

    // A point on the floor (y = 0), its smoothed normal tilted
    static SceneIntersection floor() {
      SceneIntersection intersection{};
      intersection.vertex = Float4(0.2f, 0.0f, -0.1f, 1.0f);
      intersection.surfaceNormal = Float4(0.0f, 1.0f, 0.0f, 0.0f);
      intersection.smoothedNormal = normalize3(Float4(0.1f, 1.0f, 0.05f, 0.0f));
      return intersection;
    }

  public:
    TEST_METHOD(onlyPlainPointLightsHaveALane) {
      Scene scene{};
      addLights(scene);
      const auto context = scene.createSpectralContext(spectral::LAMBDA_MIN + 0.5f * spectral::LAMBDA_RANGE);
      for (ASizeT i = 0; i < 11; ++i) {
        Assert::AreEqual(i != 2 && i != 5 && i != 9, context.pointLights.isPlain(i), L"plain", LINE_INFO());
      }
    }

    TEST_METHOD(weightsAreTheLightsUnshadowedDiffuseLight) {
      // the cosine to the smoothed normal per squared distance times the emittance summed over the wavelengths, for
      // the lights that light the point
      Scene scene{};
      addLights(scene);
      const auto context = scene.createSpectralContext(spectral::LAMBDA_MIN + 0.5f * spectral::LAMBDA_RANGE);
      const auto intersection = floor();
      const auto cutoff = Float4(Cutoff);
      auto lit = 0;
      for (ASizeT first = 0; first < 11; first += PointLightLanes::BlockSize) {
        alignas(YMM_ALIGNMENT) Float weights[PointLightLanes::BlockSize];
        const auto bits = context.pointLights.pickWeights(first, intersection, cutoff, weights);
        for (ASizeT lane = 0; lane < PointLightLanes::BlockSize; ++lane) {
          const auto index = first + lane;
          const auto isLit = ((bits >> lane) & 1u) != 0u;
          if (index >= 11 || index == 2 || index == 3 || index == 5 || index == 7 || index == 9) {
            Assert::IsFalse(isLit, L"no light, no plain point light, below the floor or below the cutoff", LINE_INFO());
            continue;
          }
          Assert::IsTrue(isLit, L"lights the point", LINE_INFO());
          ++lit;
          const auto &light = *scene.getLights()[index];
          const auto toLight = light.position - intersection.vertex;
          const auto distance = static_cast<double>(length3(toLight));
          const auto cosine = static_cast<double>(dot3(toLight, intersection.smoothedNormal)) / distance;
          const auto expected =
              cosine / (distance * distance) * static_cast<double>(horizontalSum(context.lightEmittance[index].data));
          Assert::AreEqual(expected, static_cast<double>(weights[lane]), 1e-5 * expected, L"weight", LINE_INFO());
        }
      }
      Assert::AreEqual(6, lit, L"the plain point lights above the floor and the cutoff", LINE_INFO());
    }

    TEST_METHOD(incidenceIsEachLightsDirectionDistanceAndCosines) {
      Scene scene{};
      addLights(scene);
      const auto context = scene.createSpectralContext(spectral::LAMBDA_MIN + 0.5f * spectral::LAMBDA_RANGE);
      const auto intersection = floor();
      Assert::IsTrue(context.pointLights.anyPlain(0) && context.pointLights.anyPlain(8), L"both blocks", LINE_INFO());
      const auto incidences = context.pointLights.incidence(0, intersection, Float4(Cutoff));
      Float3 directions[PointLightLanes::BlockSize];
      alignas(YMM_ALIGNMENT) Float distances[PointLightLanes::BlockSize];
      alignas(YMM_ALIGNMENT) Float cosines[PointLightLanes::BlockSize];
      alignas(YMM_ALIGNMENT) Float attenuated[PointLightLanes::BlockSize];
      store(incidences.directions, directions);
      store(incidences.distances, distances);
      store(incidences.diffuseIntensities, cosines);
      store(incidences.attenuatedDiffuseIntensities, attenuated);
      for (const ASizeT lane : {0, 1, 4, 6}) {
        Assert::IsTrue(((incidences.lit >> lane) & 1u) != 0u, L"lit", LINE_INFO());
        const auto toLight = scene.getLights()[lane]->position - intersection.vertex;
        const auto distance = length3(toLight);
        const auto direction = zeroW(toLight) / Float4(distance);
        const auto cosine = dot3(direction, intersection.smoothedNormal);
        Assert::AreEqual(0.0f, length3(convert<Float4>(directions[lane]) - direction), 1e-6f, L"direction", LINE_INFO());
        Assert::AreEqual(distance, distances[lane], 1e-5f, L"distance", LINE_INFO());
        Assert::AreEqual(cosine, cosines[lane], 1e-6f, L"cosine", LINE_INFO());
        Assert::AreEqual(cosine / (distance * distance), attenuated[lane], 1e-6f, L"attenuated", LINE_INFO());
      }
    }

    TEST_METHOD(pointEmitterSpotsHaveALaneLitInsideTheirCone) {
      // a point light, spots with point emitters 2 above the floor point (aimed at it, aimed away, with a honeycomb and
      // a rectangle shutter, a closed shutter) and a spot with an emitter disc
      Scene scene{};
      const auto intersection = floor();
      const auto spotAbove = [&intersection](const Float4 &axis) {
        auto light = std::make_unique<LightInfo>();
        light->position = intersection.vertex + Float4(0.3f, 2.0f, 0.1f, 0.0f);
        light->emittance = RGBS(1.0f, 0.8f, 0.6f);
        SpotLightGeometry spot{};
        spot.axis = normalize3(axis);
        spot.tangentU = normalize3(cross3(spot.axis, Float4(0.0f, 0.0f, 1.0f, 0.0f)));
        spot.tangentV = cross3(spot.axis, spot.tangentU);
        spot.length = 0.4f;
        spot.shutterHalfSize = Float4(0.2f, 0.1f, 0.0f, 0.0f);
        light->spot = spot;
        return light;
      };
      auto point = std::make_unique<LightInfo>();
      point->position = Float4(1.0f, 2.0f, 0.0f, 1.0f);
      point->emittance = RGBS(1.0f, 1.0f, 1.0f);
      scene.getLights().push_back(std::move(point));
      const auto aim = Float4(-0.3f, -2.0f, -0.1f, 0.0f);
      scene.getLights().push_back(spotAbove(aim));
      scene.getLights().push_back(spotAbove(Float4(1.0f, -0.2f, 0.0f, 0.0f)));
      auto filtered = spotAbove(aim + Float4(0.2f, 0.0f, 0.0f, 0.0f));
      filtered->spot->shutterShape = SpotShape::Rectangle;
      filtered->spot->honeycombSlope = 1.5f;
      scene.getLights().push_back(std::move(filtered));
      auto closed = spotAbove(aim);
      closed->spot->shutterHalfSize = Zero<Float4>();
      scene.getLights().push_back(std::move(closed));
      auto disc = spotAbove(aim);
      disc->spot->emitterHalfSize = Float4(0.05f, 0.05f, 0.0f, 0.0f);
      scene.getLights().push_back(std::move(disc));

      const auto context = scene.createSpectralContext(spectral::LAMBDA_MIN + 0.5f * spectral::LAMBDA_RANGE);
      for (ASizeT i = 0; i < 5; ++i) {
        Assert::IsTrue(context.pointLights.isPlain(i), L"a lane", LINE_INFO());
      }
      Assert::IsFalse(context.pointLights.isPlain(5), L"an emitter of an area has none", LINE_INFO());

      const auto incidences = context.pointLights.incidence(0, intersection, Float4(Cutoff));
      Assert::AreEqual(UInt_32{0b1011u}, incidences.lit, L"the point light and the spots aimed at the point",
                       LINE_INFO());
      Float3 directions[PointLightLanes::BlockSize];
      alignas(YMM_ALIGNMENT) Float distances[PointLightLanes::BlockSize];
      alignas(YMM_ALIGNMENT) Float shadowDistances[PointLightLanes::BlockSize];
      alignas(YMM_ALIGNMENT) Float attenuated[PointLightLanes::BlockSize];
      store(incidences.directions, directions);
      store(incidences.distances, distances);
      store(incidences.shadowDistances, shadowDistances);
      store(incidences.attenuatedDiffuseIntensities, attenuated);
      for (const ASizeT lane : {0, 1, 3}) {
        const auto &light = *scene.getLights()[lane];
        const auto emitter = light.isSpot() ? light.position + light.spot->emitterOffset() : light.position;
        const auto toLight = emitter - intersection.vertex;
        const auto distance = length3(toLight);
        const auto cosine = dot3(toLight, intersection.smoothedNormal) / distance;
        const auto factor = light.isSpot() ? light.spot->pointEmitterFactor(intersection.vertex - light.position) : 1.0f;
        Assert::IsTrue(factor > 0.0f && factor <= 1.0f, L"inside the cone", LINE_INFO());
        Assert::AreEqual(distance, distances[lane], 1e-5f, L"to the emitter", LINE_INFO());
        Assert::AreEqual(cosine / (distance * distance) * factor, attenuated[lane], 1e-6f, L"attenuated",
                         LINE_INFO());
        // the shadow ray ends at the shutter
        const auto end = intersection.vertex + convert<Float4>(directions[lane]) * shadowDistances[lane];
        const auto expected =
            light.isSpot() ? dot3(end - light.position, light.spot->axis) : shadowDistances[lane] - distances[lane];
        Assert::AreEqual(0.0f, expected, 1e-5f, L"where the shadow ray ends", LINE_INFO());
      }
    }

    TEST_METHOD(aContextWithoutLightsHasNoLanes) {
      const auto scene = Scene();
      const auto context = scene.createSpectralContext(spectral::LAMBDA_MIN);
      Assert::IsTrue(context.lightEmittance.empty(), L"no lights", LINE_INFO());
    }
  };
}
