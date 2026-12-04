#include "raytracing_tests.h"

#include <raytracing/common/RefractionIndices.h>
#include <raytracing/common/StatisticsCookie.h>
#include <raytracing/geometry/forms/Box.h>
#include <raytracing/geometry/forms/Disc.h>
#include <raytracing/geometry/forms/RoundCone.h>
#include <raytracing/geometry/forms/Sphere.h>
#include <raytracing/geometry/forms/Torus.h>
#include <raytracing/scene/Resources.h>
#include <raytracing/scene/Scene.h>
#include <raytracing/shading/BoxLightFaces.h>
#include <raytracing/shading/shaders/EnvironmentShader.h>
#include <raytracing/shading/PhotometricProfile.h>
#include <raytracing/shading/Raytrace.h>
#include <raytracing/shading/SceneShaderContainment.h>
#include <raytracing/shading/SphereLightCap.h>
#include <raytracing/shading/SpotLightPatch.h>
#include <raytracing/shading/SurfaceLightView.h>
#include <raytracing/shading/brdf/apply_brdf.h>
#include <raytracing/shading/brdf/SpecularFresnel.h>
#include <raytracing/shading/brdf/ggx.h>
#include <raytracing/shading/power_heuristic.h>
#include <raytracing/shading/sampling.h>
#include <raytracing/shading/spectral/wavelengths.h>
#include <raytracing/shading/tangent_frame.h>

#include <algorithm>
#include <cmath>
#include <numbers>

namespace raytracer::test {
  TEST_CLASS(SceneShaderTest) {
    // The specular lobe of an opaque surface of the F0 and weight 1
    static brdf::SpecularFresnel opaqueLobe(const Float F0) {
      return brdf::SpecularFresnel::opaque(One<spectral::SpectralVector>(), spectral::SpectralVector(F0));
    }

    // The compensation of the multiple scattering of the lobe of F0 1 seen at the cosine (Turquin 2019)
    static double multipleScattering(const Float cosine, const Float roughness) {
      return static_cast<double>(x1(opaqueLobe(1.0f).multipleScattering(cosine, roughness)));
    }

    // A point on the floor (y = -1) lit by a white light above it (y = 2, a point light or a sphere light of the
    // radius), with a sphere in between at the origin. Returns the diffuse lighting of the point, averaged over the
    // wavelengths.
    static Float diffuseBelowSphere(
        const Float4 &transmittance, const Float refractionIndex, const Float sphereRadius = 0.5f,
        const Float lightRadius = 0.0f, const ASizeT sphereLightSamples = 16
    ) {
      Scene scene{};
      auto sphere = std::make_unique<SceneObject>("sphere");
      sphere->setForm(std::make_unique<Sphere>());
      sphere->scale(Float3(sphereRadius, sphereRadius, sphereRadius));
      const auto none = Zero<Float4>();
      sphere->setDiffusionShader(std::make_unique<Resources::ConstMaterialShader>(none));
      // a specular lobe of weight 1: glass lets 1 - its Fresnel reflectance pass
      sphere->setReflectanceShader(std::make_unique<Resources::ConstMaterialShader>(Float4(1.0f, 1.0f, 1.0f, 0.0f)));
      sphere->setSpecularShader(std::make_unique<Resources::ConstMaterialShader>(none));
      sphere->setRoughnessShader(std::make_unique<Resources::ConstMaterialShader>(none));
      sphere->setEmittanceShader(std::make_unique<Resources::ConstMaterialShader>(none));
      sphere->setTransmittanceShader(std::make_unique<Resources::ConstMaterialShader>(transmittance));
      sphere->setRefractionEtaShader(std::make_unique<Resources::ConstMaterialShader>(
          RefractionIndices::refractionEta(RefractionIndices::Vacuum, refractionIndex)
      ));
      scene.getSceneObjects().push_back(std::move(sphere));
      scene.buildSceneGraph();

      auto light = std::make_unique<LightInfo>();
      light->position = Float4(0.0f, 2.0f, 0.0f, 1.0f);
      light->emittance = RGBS(1.0f, 1.0f, 1.0f);
      light->radius = lightRadius;
      scene.getLights().push_back(std::move(light));

      const auto context = scene.createSpectralContext(spectral::LAMBDA_MIN + 0.5f * spectral::LAMBDA_RANGE);
      SceneIntersection floor{};
      floor.vertex = Float4(0.0f, -1.0f, 0.0f, 1.0f);
      floor.surfaceNormal = Float4(0.0f, 1.0f, 0.0f, 0.0f);
      floor.smoothedNormal = floor.surfaceNormal;
      const Raytrace incident{
          RayCast{Ray{Float4(0.0f, 0.0f, -2.0f, 1.0f), normalize3(Float4(0.0f, -1.0f, 2.0f, 0.0f))},
                  Zero<Float4::VectorBoolType>(), Size2(0, 0), 100.0f},
          nullptr, 0, 1.0f, &context
      };
      PerLightShadowCache::ShadowCacheType shadowCache(1);
      StatisticsCookie statistics{};

      const auto lighting = scene.sampleLighting(
          incident, Float4(1e-6f), 0.5f, brdf::SpecularFresnel(), floor, sphereLightSamples, 0, 0,
          shadowCache, statistics
      );
      return horizontalSum(lighting.diffuse.data) / 8.0f;
    }

    // A white light 3 above a floor point, dimmed to 1/16 at the point, as SceneShader::sample lights the point
    // for a ray of the visibility index and the importance, with the cutoff 1/512. Returns the diffuse lighting.
    static Float dimLightFor(const Float visibilityIndex, const Float importance) {
      Scene scene{};
      auto aside = std::make_unique<SceneObject>("sphere aside");
      aside->setForm(std::make_unique<Sphere>());
      aside->translate(Float3(5.0f, 0.0f, 0.0f));
      scene.getSceneObjects().push_back(std::move(aside));
      scene.buildSceneGraph();

      auto light = std::make_unique<LightInfo>();
      light->position = Float4(0.0f, 2.0f, 0.0f, 1.0f);
      // an intensity of 9/16 at the distance 3: the irradiance 1/16
      light->emittance = RGBS(0.5625f, 0.5625f, 0.5625f);
      scene.getLights().push_back(std::move(light));

      const auto context = scene.createSpectralContext(spectral::LAMBDA_MIN + 0.5f * spectral::LAMBDA_RANGE);
      SceneIntersection floor{};
      floor.vertex = Float4(0.0f, -1.0f, 0.0f, 1.0f);
      floor.surfaceNormal = Float4(0.0f, 1.0f, 0.0f, 0.0f);
      floor.smoothedNormal = floor.surfaceNormal;
      PerLightShadowCache::ShadowCacheType shadowCache(1);
      StatisticsCookie statistics{};
      SceneShaderContainment containment{shadowCache, statistics};
      containment.incidentRay = Raytrace{
          RayCast{Ray{Float4(0.0f, 0.0f, -2.0f, 1.0f), normalize3(Float4(0.0f, -1.0f, 2.0f, 0.0f))},
                  Zero<Float4::VectorBoolType>(), Size2(0, 0), 100.0f},
          nullptr, 1, visibilityIndex, &context
      };
      containment.incidentRay.importance = importance;
      containment.roughness = 0.5f;
      containment.visibilityCutoff = 1.0f / 512.0f;

      const auto lighting = scene.sample(containment, floor);
      return horizontalSum(lighting.diffuse.data) / 8.0f;
    }

    // An object of the form with the transmittance and refraction index (and a specular lobe of weight 1), nothing else
    static std::unique_ptr<SceneObject> occluder(
        std::unique_ptr<const Form> form, const Float3 &scale, const Float3 &translation,
        const Float4 &transmittance = Zero<Float4>(), const Float refractionIndex = RefractionIndices::Glass
    ) {
      auto object = std::make_unique<SceneObject>("occluder");
      object->setForm(std::move(form));
      object->scale(scale);
      object->translate(translation);
      const auto none = Zero<Float4>();
      object->setDiffusionShader(std::make_unique<Resources::ConstMaterialShader>(none));
      object->setReflectanceShader(std::make_unique<Resources::ConstMaterialShader>(Float4(1.0f, 1.0f, 1.0f, 0.0f)));
      object->setSpecularShader(std::make_unique<Resources::ConstMaterialShader>(none));
      object->setRoughnessShader(std::make_unique<Resources::ConstMaterialShader>(none));
      object->setEmittanceShader(std::make_unique<Resources::ConstMaterialShader>(none));
      object->setTransmittanceShader(std::make_unique<Resources::ConstMaterialShader>(transmittance));
      object->setRefractionEtaShader(
          std::make_unique<Resources::ConstMaterialShader>(
              RefractionIndices::refractionEta(RefractionIndices::Vacuum, refractionIndex)
          )
      );
      return object;
    }

    // An opaque sphere of the radius at the origin
    static std::unique_ptr<SceneObject> sphereOccluder(const Float radius) {
      return occluder(std::make_unique<Sphere>(), Float3(radius, radius, radius), Float3(0.0f, 0.0f, 0.0f));
    }

    // A sphere far off to the side, which hides nothing
    static std::unique_ptr<SceneObject> nothing() {
      return occluder(std::make_unique<Sphere>(), Float3(1.0f, 1.0f, 1.0f), Float3(50.0f, 0.0f, 0.0f));
    }

    // A white square light of radiance 1 and the half size at the height, emitting downwards
    static std::unique_ptr<LightInfo> squareLight(const Float halfSize, const Float height) {
      auto light = std::make_unique<LightInfo>();
      light->position = Float4(0.0f, height, 0.0f, 1.0f);
      light->emittance = RGBS(1.0f, 1.0f, 1.0f);
      light->halfExtents = Float4(halfSize, 0.0f, halfSize, 0.0f);
      light->emittingFaces = LightInfo::faceBit(1, false);
      return light;
    }

    struct FloorLighting {
      Float diffuse;
      Float specular;
    };

    // The lighting of a point on the floor (y = -1, seen from (0, 0, -2)) by the light, with the object in the scene
    // and up to the samples shadow rays: diffuse and specular, averaged over the wavelengths and divided by the
    // average of upsampled white
    static FloorLighting floorLighting(
        std::unique_ptr<SceneObject> object, std::unique_ptr<LightInfo> light, const ASizeT samples = 16,
        const Float roughness = 0.5f, const Float F0 = 0.0f, const ASizeT glossyRays = 0, const bool fromBelow = false
    ) {
      Scene scene{};
      scene.getSceneObjects().push_back(std::move(object));
      scene.buildSceneGraph();
      scene.getLights().push_back(std::move(light));

      const auto context = scene.createSpectralContext(spectral::LAMBDA_MIN + 0.5f * spectral::LAMBDA_RANGE);
      SceneIntersection floor{};
      floor.vertex = Float4(0.0f, -1.0f, 0.0f, 1.0f);
      floor.surfaceNormal = Float4(0.0f, 1.0f, 0.0f, 0.0f);
      floor.smoothedNormal = floor.surfaceNormal;
      const auto direction = normalize3(Float4(0.0f, fromBelow ? 1.0f : -1.0f, 2.0f, 0.0f));
      floor.reflectedDirection = Float4(0.0f, -y(direction), z(direction), 0.0f);
      floor.smoothedNdotI = Float4(dot3(floor.smoothedNormal, direction));
      const Raytrace incident{
          RayCast{Ray{Float4(0.0f, fromBelow ? -2.0f : 0.0f, -2.0f, 1.0f), direction},
                  Zero<Float4::VectorBoolType>(), Size2(0, 0), 100.0f},
          nullptr, 0, 1.0f, &context
      };
      PerLightShadowCache::ShadowCacheType shadowCache(1);
      StatisticsCookie statistics{};

      const auto lighting = scene.sampleLighting(
          incident, Float4(1e-6f), roughness, opaqueLobe(F0), floor, samples, glossyRays, 0,
          shadowCache, statistics
      );
      const auto white = horizontalSum(context.fromRGB(Float4(1.0f, 1.0f, 1.0f, 0.0f)).data);
      return {horizontalSum(lighting.diffuse.data) / white, horizontalSum(lighting.specular.data) / white};
    }

    // The floor point of floorLighting, seen from (0, 0, -2)
    static SceneIntersection floorPoint() {
      SceneIntersection floor{};
      floor.vertex = Float4(0.0f, -1.0f, 0.0f, 1.0f);
      floor.surfaceNormal = Float4(0.0f, 1.0f, 0.0f, 0.0f);
      floor.smoothedNormal = floor.surfaceNormal;
      floor.smoothedNdotI = Float4(dot3(floor.smoothedNormal, normalize3(Float4(0.0f, -1.0f, 2.0f, 0.0f))));
      return floor;
    }

    struct PointDensity {
      SceneShader::LightPointDensity density;
      // the radiance averaged over the wavelengths, divided by the average of upsampled white
      Float radiance;
    };

    // SceneShader::lightPointDensity of the light, alone in a scene, towards its point toPoint from the intersection
    // (seen from (0, 0, -2) as floorLighting's point), with the cutoff
    static PointDensity densityAt(
        const LightInfo &light, const SceneIntersection &intersection, const Float4 &toPoint,
        const Float cutoff = 1e-6f
    ) {
      Scene scene{};
      scene.getSceneObjects().push_back(nothing());
      scene.buildSceneGraph();
      scene.getLights().push_back(std::make_unique<LightInfo>(light));
      const auto context = scene.createSpectralContext(spectral::LAMBDA_MIN + 0.5f * spectral::LAMBDA_RANGE);
      const Raytrace incident{
          RayCast{Ray{Float4(0.0f, 0.0f, -2.0f, 1.0f), normalize3(intersection.vertex - Float4(0, 0, -2, 1))},
                  Zero<Float4::VectorBoolType>(), Size2(0, 0), 100.0f},
          nullptr, 0, 1.0f, &context
      };
      const auto density =
          scene.lightPointDensity(*scene.getLights().front(), incident, Float4(cutoff), intersection, toPoint);
      const auto white = horizontalSum(context.fromRGB(Float4(1.0f, 1.0f, 1.0f, 0.0f)).data);
      return {density, horizontalSum(density.radiance.data) / white};
    }

    // The glossy rays' part of a light's highlight at the floor point of floorLighting (F0 = 1) with multiple
    // importance sampling, as Raytracer::traceGlossyReflection weighs the emitter: VNDF samples that find the light
    // (distanceTo, negative for a miss) add its radiance times F * G2 / G1(V), weighed by the power heuristic against
    // the light's shadow rays. The estimate of glossyRays rays, from many more.
    template <typename DistanceTo>
    static double glossyPart(
        const LightInfo &light, const Float roughness, const ASizeT glossyRays, const ASizeT lightSamples,
        const DistanceTo &distanceTo
    ) {
      const auto floor = floorPoint();
      const auto N = floor.smoothedNormal;
      const auto V = -normalize3(Float4(0.0f, -1.0f, 2.0f, 0.0f));
      const auto NoV = dot3(N, V);
      Scene scene{};
      scene.getSceneObjects().push_back(nothing());
      scene.buildSceneGraph();
      scene.getLights().push_back(std::make_unique<LightInfo>(light));
      const auto context = scene.createSpectralContext(spectral::LAMBDA_MIN + 0.5f * spectral::LAMBDA_RANGE);
      const Raytrace incident{
          RayCast{Ray{Float4(0.0f, 0.0f, -2.0f, 1.0f), -V}, Zero<Float4::VectorBoolType>(), Size2(0, 0), 100.0f},
          nullptr, 0, 1.0f, &context
      };
      const auto white = horizontalSum(context.fromRGB(Float4(1.0f, 1.0f, 1.0f, 0.0f)).data);
      constexpr ASizeT Samples = 1 << 16;
      auto sum = 0.0;
      for (ASizeT i = 0; i < Samples; ++i) {
        const auto L = brdf::sampleGGX(N, V, sequencePoint2D(7u, i), roughness);
        const auto NoL = dot3(N, L);
        const auto distance = distanceTo(L);
        if (!(NoL > 0.0f) || distance < 0.0f) {
          continue;
        }
        const auto density =
            scene.lightPointDensity(*scene.getLights().front(), incident, Float4(1e-6f), floor, L * distance);
        if (!density.emits) {
          continue;
        }
        const auto radiance = horizontalSum(density.radiance.data) / white;
        const auto NoH = dot3(N, normalize3(V + L));
        const auto weight = powerHeuristic(
            static_cast<Float>(glossyRays), brdf::pdfGGX(NoV, NoH, roughness), static_cast<Float>(lightSamples),
            density.pdf
        );
        sum += static_cast<double>(
            radiance * brdf::ggxG_smith(NoV, NoL, roughness) / brdf::smithG1(NoV, roughness) * weight
        );
      }
      return sum / static_cast<double>(Samples);
    }

    // A sphere light of radiance 1 (the intensity pi r^2 with quadratic falloff) and the radius, the distance along the
    // floor point's reflection (0, 1, 2) / sqrt(5)
    static std::unique_ptr<LightInfo> sphereLightInReflection(const Float radius, const Float distance) {
      auto light = std::make_unique<LightInfo>();
      light->position = Float4(0.0f, -1.0f, 0.0f, 1.0f) + normalize3(Float4(0.0f, 1.0f, 2.0f, 0.0f)) * distance;
      light->emittance = RGBS(zeroW(Float4(Pi<Float>() * radius * radius)));
      light->radius = radius;
      return light;
    }

    // The distance from the floor point along L to the sphere light's near side, negative for a miss
    static Float distanceToSphere(const LightInfo &light, const Float4 &L) {
      const auto toCenter = light.position - Float4(0.0f, -1.0f, 0.0f, 1.0f);
      const auto along = dot3(toCenter, L);
      const auto squared = sqr(light.radius) - (dot3(toCenter, toCenter) - sqr(along));
      return squared >= 0.0f ? along - std::sqrt(squared) : -1.0f;
    }

    // The integral of the GGX BRDF (F = 1) times the cosine over the sphere light's solid angle, seen from the floor
    // point, in polar coordinates around the direction to its center
    static double sphereLightHighlightReference(const LightInfo &light, const Float roughness) {
      const auto floor = floorPoint();
      const auto V = -normalize3(Float4(0.0f, -1.0f, 2.0f, 0.0f));
      const auto cap = SphereLightCap(light, floor.vertex);
      const auto maxAngle = std::asin(static_cast<double>(light.radius / cap.centerDistance));
      constexpr int Steps = 1000;
      auto sum = 0.0;
      for (auto i = 0; i < Steps; ++i) {
        const auto angle = maxAngle * (i + 0.5) / Steps;
        for (auto j = 0; j < Steps; ++j) {
          const auto around = 2.0 * Pi<double>() * (j + 0.5) / Steps;
          const auto L = normalize3(
              cap.w * static_cast<Float>(std::cos(angle))
              + (cap.u * static_cast<Float>(std::cos(around)) + cap.v * static_cast<Float>(std::sin(around)))
                    * static_cast<Float>(std::sin(angle))
          );
          const auto NoL = y(L);
          if (NoL <= 0.0f) {
            continue;
          }
          const auto H = normalize3(V + L);
          sum += static_cast<double>(brdf::evaluateGGX_DG(y(V), NoL, y(H), roughness)) * NoL * std::sin(angle);
        }
      }
      return sum * maxAngle / Steps * 2.0 * Pi<double>() / Steps;
    }

    // A white spot light at the height aimed down at floorLighting's point: an emitter disc of the radius (radiance 1;
    // a point emitter of intensity 1 for radius 0) 0.5 behind a disc shutter of radius 0.3, with a honeycomb of the slope
    static std::unique_ptr<LightInfo> spotLight(
        const Float height, const Float emitterRadius = 0.2f, const Float honeycombSlope = 0.0f
    ) {
      auto light = std::make_unique<LightInfo>();
      light->position = Float4(0.0f, height, 0.0f, 1.0f);
      light->emittance = RGBS(1.0f, 1.0f, 1.0f);
      SpotLightGeometry spot{};
      spot.emitterHalfSize = Float4(emitterRadius, emitterRadius, 0.0f, 0.0f);
      spot.shutterHalfSize = Float4(0.3f, 0.3f, 0.0f, 0.0f);
      spot.length = 0.5f;
      spot.honeycombSlope = honeycombSlope;
      light->spot = spot;
      return light;
    }

    // A white spot light of radiance 1 with its shutter the distance along floorLighting's reflection (by default at
    // (0, 2, 6)), aimed back at the floor point: an emitter disc of the radius the length behind a disc shutter
    static std::unique_ptr<LightInfo> spotLightInReflection(
        const Float distance = std::sqrt(45.0f), const Float emitterRadius = 0.2f, const Float shutterRadius = 0.3f,
        const Float length = 0.5f
    ) {
      const auto reflection = normalize3(Float4(0.0f, 1.0f, 2.0f, 0.0f));
      auto light = spotLight(2.0f, emitterRadius);
      light->position = floorPoint().vertex + reflection * distance;
      auto &spot = *light->spot;
      spot.shutterHalfSize = Float4(shutterRadius, shutterRadius, 0.0f, 0.0f);
      spot.length = length;
      spot.axis = -reflection;
      spot.tangentU = normalize3(cross3(OneY<Float4>(), spot.axis));
      spot.tangentV = cross3(spot.axis, spot.tangentU);
      return light;
    }

    // Where a ray from floorLighting's point in the unit direction meets the spot's opening, -1 where it misses it
    static Float distanceToOpening(const LightInfo &light, const Float4 &L) {
      const auto &spot = *light.spot;
      const auto toShutter = light.position - floorPoint().vertex;
      const auto distance = dot3(toShutter, spot.axis) / dot3(L, spot.axis);
      if (!(distance > 0.0f)) {
        return -1.0f;
      }
      return spot.withinShutter(spot.frameCoordinates(L * distance - toShutter), 0.0f) ? distance : -1.0f;
    }

    // The highlight of the spot light (radiance 1, F = 1) at floorLighting's point: the GGX BRDF integrated over the
    // part of its emitter seen through the shutter, from many points spread evenly over it
    static double spotLightHighlightReference(const LightInfo &light, const Float roughness) {
      const auto floor = floorPoint();
      const SpotLightPatch patch(light, floor.vertex, floor.smoothedNormal);
      const auto V = -normalize3(Float4(0.0f, -1.0f, 2.0f, 0.0f));
      const auto offset = sequenceOffset2D(Zero<UInt_32>());
      constexpr ASizeT Samples = 1 << 16;
      auto sum = 0.0;
      for (ASizeT first = 0; first < Samples; first += Float8::SIZE) {
        Float8 xiX, xiY;
        sequencePoints2D(offset, first, xiX, xiY);
        Float3 toPoints[Float8::SIZE];
        store(patch.samplePoints(xiX, xiY), toPoints);
        for (const auto &point : toPoints) {
          const auto toPoint = convert<Float4>(point);
          const auto distanceSquared = dot3(toPoint, toPoint);
          const auto L = toPoint / std::sqrt(distanceSquared);
          const auto NoL = y(L);
          const auto emitterCosine = -dot3(L, patch.normal);
          sum += static_cast<double>(brdf::evaluateGGX_DG(y(V), NoL, y(normalize3(V + L)), roughness) * NoL
                                     * emitterCosine / distanceSquared);
        }
      }
      return sum * static_cast<double>(patch.area) / static_cast<double>(Samples);
    }

    // The irradiance per radiance of the spot light at the floor point, without shadows
    static Float spotLightIrradiance(const LightInfo &light) {
      return SpotLightPatch(light, Float4(0.0f, -1.0f, 0.0f, 1.0f), Float4(0, 1, 0, 0)).projectedSolidAngle;
    }

    // The irradiance per radiance of the square light at the floor point, without shadows
    static Float squareLightIrradiance(const Float halfSize, const Float height) {
      return BoxLightFaces(*squareLight(halfSize, height), Float4(0.0f, -1.0f, 0.0f, 1.0f), Float4(0, 1, 0, 0))
          .projectedSolidAngle;
    }

    // The bounces of a ray (in the spot's frame: x, y across, z along the axis out of the shutter, the emitter's plane
    // at z = -length) from a point of the opening into a mirrored hull until it meets the emitter, in double
    // precision: a cone between discs (radius e at the emitter, a at the shutter) or a pyramid between squares (half
    // sizes e and a); -1 where it leaves through the opening, meets the back beside the emitter or runs out of bounces
    static int hullBounces(double p[3], double d[3], const bool cone, const double e, const double a,
                           const double length, const int maxBounces) {
      constexpr auto none = 1e300;
      const auto slope = (a - e) / length;
      for (int bounce = 0; bounce <= maxBounces; ++bounce) {
        const auto toEmitter = d[2] < 0.0 ? (-length - p[2]) / d[2] : none;
        const auto toShutter = d[2] > 0.0 ? -p[2] / d[2] : none;
        auto toWall = none;
        double n[3] = {0.0, 0.0, 0.0};
        if (cone) {
          const auto radius = e + slope * (p[2] + length);
          const auto qa = d[0] * d[0] + d[1] * d[1] - slope * slope * d[2] * d[2];
          const auto qb = 2.0 * (p[0] * d[0] + p[1] * d[1] - radius * slope * d[2]);
          const auto qc = p[0] * p[0] + p[1] * p[1] - radius * radius;
          const auto discriminant = qb * qb - 4.0 * qa * qc;
          if (discriminant >= 0.0) {
            for (const auto sign : {-1.0, 1.0}) {
              const auto t = (-qb + sign * std::sqrt(discriminant)) / (2.0 * qa);
              if (t > 1e-9 && t < toWall && radius + slope * d[2] * t > 0.0) {
                toWall = t;
              }
            }
          }
          if (toWall < none) {
            const double h[3] = {p[0] + d[0] * toWall, p[1] + d[1] * toWall, p[2] + d[2] * toWall};
            const double g[3] = {h[0], h[1], -slope * (e + slope * (h[2] + length))};
            const auto gl = std::sqrt(g[0] * g[0] + g[1] * g[1] + g[2] * g[2]);
            for (int k = 0; k < 3; ++k) {
              n[k] = g[k] / gl;
            }
          }
        } else {
          // the walls x, y = +-(e + slope (z + length)): normals (+-1, 0, -slope), (0, +-1, -slope)
          for (int axis = 0; axis < 2; ++axis) {
            for (const auto side : {-1.0, 1.0}) {
              double m[3] = {0.0, 0.0, -slope};
              m[axis] = side;
              const auto ml = std::sqrt(1.0 + slope * slope);
              const auto toward = (m[0] * d[0] + m[1] * d[1] + m[2] * d[2]) / ml;
              const auto offset = (e + slope * length) / ml;
              const auto t = (offset - (m[0] * p[0] + m[1] * p[1] + m[2] * p[2]) / ml) / toward;
              if (toward > 0.0 && t > 1e-9 && t < toWall) {
                toWall = t;
                for (int k = 0; k < 3; ++k) {
                  n[k] = m[k] / ml;
                }
              }
            }
          }
        }
        if (toWall < toEmitter && toWall < toShutter) {
          const auto dn = d[0] * n[0] + d[1] * n[1] + d[2] * n[2];
          for (int k = 0; k < 3; ++k) {
            p[k] += d[k] * toWall;
            d[k] -= 2.0 * dn * n[k];
          }
          continue;
        }
        if (toEmitter <= toShutter && toEmitter < none) {
          const auto u = p[0] + d[0] * toEmitter;
          const auto v = p[1] + d[1] * toEmitter;
          const auto within = cone ? u * u + v * v <= e * e : std::abs(u) <= e && std::abs(v) <= e;
          return within ? bounce : -1;
        }
        return -1;
      }
      return -1;
    }

    // The irradiance per radiance of a mirrored spot (spotLight(2): its shutter 3 above floorLighting's point, aimed
    // down; the emitter e, the shutter a, the length) at the floor point, the reflectance to each path's bounces: the
    // cosines per squared distance of the opening's cells whose ray meets the emitter
    static double mirroredHullReference(const bool cone, const double e, const double a, const double length,
                                        const double reflectance, const int maxBounces) {
      constexpr int Steps = 700;
      const auto cell = 4.0 * a * a / (static_cast<double>(Steps) * Steps);
      auto sum = 0.0;
      for (int i = 0; i < Steps; ++i) {
        const auto u = -a + (i + 0.5) * 2.0 * a / Steps;
        for (int j = 0; j < Steps; ++j) {
          const auto v = -a + (j + 0.5) * 2.0 * a / Steps;
          if (cone && u * u + v * v > a * a) {
            continue;
          }
          // from the floor point (0, -1, 0) to the opening's point (u, 2, v): in the spot's frame (x, z, -y)
          const double toCell[3] = {u, 3.0, v};
          const auto distanceSquared = toCell[0] * toCell[0] + toCell[1] * toCell[1] + toCell[2] * toCell[2];
          const auto distance = std::sqrt(distanceSquared);
          double p[3] = {u, v, 0.0};
          double d[3] = {toCell[0] / distance, toCell[2] / distance, -toCell[1] / distance};
          const auto bounces = hullBounces(p, d, cone, e, a, length, maxBounces);
          if (bounces < 0) {
            continue;
          }
          const auto cosine = toCell[1] / distance;
          sum += std::pow(reflectance, bounces) * cosine * cosine / distanceSquared * cell;
        }
      }
      return sum;
    }

  public:
    // The diffuse light of a white environment (latitude-longitude, radiance 1) at floorLighting's point, by up to the
    // samples of the environment light's shadow rays, weighed against the diffuse rays (0: none), divided by the
    // average of upsampled white
    static Float environmentLighting(const ASizeT samples, const ASizeT diffuseRays) {
      HDRImage image(Size2(8, 4));
      for (ASizeT index = 0; index < 32; ++index) {
        image[index] = Float4(1.0f, 1.0f, 1.0f, 0.0f);
      }
      Scene scene{};
      scene.getSceneObjects().push_back(nothing());
      scene.buildSceneGraph();
      scene.setBackgroundShader(std::make_unique<EnvironmentShader>(image, EnvironmentProjection::LatitudeLongitude));
      const auto context = scene.createSpectralContext(spectral::LAMBDA_MIN + 0.5f * spectral::LAMBDA_RANGE);
      const auto floor = floorPoint();
      const Raytrace incident{
          RayCast{Ray{Float4(0.0f, 0.0f, -2.0f, 1.0f), normalize3(Float4(0.0f, -1.0f, 2.0f, 0.0f))},
                  Zero<Float4::VectorBoolType>(), Size2(0, 0), 100.0f},
          nullptr, 0, 1.0f, &context
      };
      PerLightShadowCache::ShadowCacheType shadowCache(1);
      StatisticsCookie statistics{};
      const auto lighting = scene.sampleLighting(
          incident, Float4(1e-6f), 0.5f, opaqueLobe(0.0f), floor, samples, 0, 0, shadowCache, statistics, diffuseRays
      );
      const auto white = horizontalSum(context.fromRGB(Float4(1.0f, 1.0f, 1.0f, 0.0f)).data);
      return horizontalSum(lighting.diffuse.data) / white;
    }

    TEST_METHOD(anEnvironmentLightsAsALight) {
      // alone, its shadow rays bring all of its irradiance, pi; weighed against as many diffuse rays, their share of
      // it: the integral of the cosine times the weight over the hemisphere (its density 1 / (4 pi), theirs cos / pi)
      constexpr ASizeT Samples = 2048;
      const auto alone = environmentLighting(Samples, 0);
      Assert::AreEqual(std::numbers::pi_v<Float>, alone, 0.02f * std::numbers::pi_v<Float>, L"alone", LINE_INFO());
      auto share = 0.0;
      constexpr int Steps = 2000;
      for (int step = 0; step < Steps; ++step) {
        const auto theta = (step + 0.5) * 0.5 * std::numbers::pi / Steps;
        const auto cosine = std::cos(theta);
        const auto weight = SceneShader::environmentWeight(
            Samples, 1.0f / (4.0f * std::numbers::pi_v<Float>), Samples, static_cast<Float>(cosine / std::numbers::pi)
        );
        share += 2.0 * std::numbers::pi * std::sin(theta) * cosine * weight * 0.5 * std::numbers::pi / Steps;
      }
      const auto weighed = environmentLighting(Samples, Samples);
      Assert::IsTrue(weighed < 0.9f * alone, L"the diffuse rays take a share", LINE_INFO());
      Assert::AreEqual(share, static_cast<double>(weighed), 0.02 * share, L"the shadow rays' share", LINE_INFO());
      Assert::AreEqual(0.0f, environmentLighting(0, Samples), 0.0f, L"without shadow rays", LINE_INFO());
    }

    TEST_METHOD(photometricLightsLightAsPointLightsByTheirProfile) {
      // a profile whose intensity falls from 1 at the nadir to 0.5 at 90 degrees, rotationally symmetric; the light 2
      // above the floor point, aimed down, then turned 45 degrees
      const auto profile = std::make_shared<const PhotometricProfile>(*PhotometricProfile::parse(
          "TILT=NONE\n1 1000 1 3 1 1 2 0 0 0\n1 1 100\n0 45 90\n0\n10 7.5 5\n"
      ));
      const auto light = [&profile](const Float4 &aim) {
        auto photometric = std::make_unique<LightInfo>();
        photometric->position = Float4(0.0f, 1.0f, 0.0f, 1.0f);
        photometric->emittance = RGBS(1.0f, 1.0f, 1.0f);
        PhotometricLightGeometry geometry{};
        geometry.profile = profile;
        geometry.axis = aim;
        geometry.tangentU = normalize3(cross3(OneZ<Float4>(), aim));
        geometry.tangentV = cross3(aim, geometry.tangentU);
        photometric->photometric = geometry;
        return photometric;
      };
      auto point = std::make_unique<LightInfo>();
      point->position = Float4(0.0f, 1.0f, 0.0f, 1.0f);
      point->emittance = RGBS(1.0f, 1.0f, 1.0f);
      const auto pointLit = floorLighting(nothing(), std::move(point)).diffuse;
      Assert::AreEqual(pointLit, floorLighting(nothing(), light(-OneY<Float4>())).diffuse, 1e-4f * pointLit,
                       L"its peak at the floor point", LINE_INFO());
      Assert::AreEqual(0.75f * pointLit,
                       floorLighting(nothing(), light(normalize3(Float4(1.0f, -1.0f, 0.0f, 0.0f)))).diffuse,
                       1e-4f * pointLit, L"45 degrees off its nadir", LINE_INFO());
    }

    TEST_METHOD(discAndTubeLightsLightByTheirOutlines) {
      // unshadowed, every shadow ray reaches the shape: the exact irradiance of its outline (ShapeLightGeometry_test
      // checks it), with and without samples; a sphere in between shadows them
      for (const auto kind : {ShapeLightKind::Disc, ShapeLightKind::Tube}) {
        const auto shapeLight = [kind] {
          auto light = std::make_unique<LightInfo>();
          light->position = Float4(0.3f, 1.0f, 0.0f, 1.0f);
          light->emittance = RGBS(1.0f, 1.0f, 1.0f);
          ShapeLightGeometry shape{};
          shape.kind = kind;
          shape.radius = kind == ShapeLightKind::Disc ? 0.4f : 0.05f;
          shape.halfLength = 0.6f;
          shape.axis = kind == ShapeLightKind::Disc ? -OneY<Float4>() : OneX<Float4>();
          shape.tangentU = OneZ<Float4>();
          shape.tangentV = cross3(shape.axis, shape.tangentU);
          light->shape = shape;
          return light;
        };
        const auto exact =
            SpotLightPatch(*shapeLight(), Float4(0.0f, -1.0f, 0.0f, 1.0f), Float4(0, 1, 0, 0)).projectedSolidAngle;
        for (const ASizeT samples : {ASizeT{16}, ASizeT{0}}) {
          const auto lit = floorLighting(nothing(), shapeLight(), samples);
          Assert::AreEqual(exact, lit.diffuse, 1e-3f * exact, L"its outline", LINE_INFO());
        }
        const auto shadowed = floorLighting(sphereOccluder(0.25f), shapeLight()).diffuse;
        Assert::IsTrue(shadowed < 0.9f * exact, L"shadowed", LINE_INFO());
      }
    }

    // A form light of radiance 1 around the position
    static std::unique_ptr<LightInfo>
    formLight(std::shared_ptr<const Form> form, const Float4 &position, const Float3 &scale) {
      auto light = std::make_unique<LightInfo>();
      light->position = position;
      light->emittance = RGBS(1.0f, 1.0f, 1.0f);
      light->form = FormLightGeometry::of(std::move(form), vectorization::scale(Identity<MFloat4x4>(), scale));
      return light;
    }

    // Its emitter: the form as an object (borrowed)
    static std::unique_ptr<SceneObject> formEmitter(const LightInfo &light, const Float3 &scale) {
      auto emitter = occluder(std::make_unique<Sphere>(), scale, convert<Float3>(light.position));
      emitter->setForm(light.form->form.get());
      return emitter;
    }

    TEST_METHOD(formLightsLightByTheirOutlineOrSurface) {
      // unshadowed, the exact irradiance (FormLightGeometry_test checks it), with and without samples; a sphere in
      // between shadows them
      const std::shared_ptr<const Form> forms[] = {
          std::make_shared<RoundCone>(0.5f, 0.5f), std::make_shared<Torus>(0.2f), std::make_shared<Box>()
      };
      const auto floor = Float4(0.0f, -1.0f, 0.0f, 1.0f);
      for (const auto &form : forms) {
        const auto scale = Float3(0.4f, 0.4f, 0.4f);
        const auto light = [&] { return formLight(form, Float4(0.3f, 1.0f, 0.0f, 1.0f), scale); };
        const auto exact = light()->form->convex()
            ? SpotLightPatch(*light(), floor, OneY<Float4>()).projectedSolidAngle
            : SurfaceLightView(*light(), floor, OneY<Float4>()).projectedSolidAngle;
        for (const ASizeT samples : {ASizeT{16}, ASizeT{0}}) {
          const auto lit = floorLighting(nothing(), light(), samples);
          Assert::AreEqual(exact, lit.diffuse, 1e-3f * exact, L"its irradiance", LINE_INFO());
        }
        const auto shadowed = floorLighting(sphereOccluder(0.25f), light()).diffuse;
        Assert::IsTrue(shadowed < 0.9f * exact, L"shadowed", LINE_INFO());
      }
    }

    TEST_METHOD(aFormLightHidesItsOwnParts) {
      // a torus seen from a little below its plane: its near side hides a part of its far one, which its emitter does
      const auto scale = Float3(0.8f, 0.8f, 0.8f);
      const auto torus = std::make_shared<Torus>(0.25f);
      auto light = formLight(torus, Float4(0.0f, -0.6f, 2.5f, 1.0f), scale);
      const auto floor = Float4(0.0f, -1.0f, 0.0f, 1.0f);
      const SurfaceLightView view(*light, floor, OneY<Float4>());
      auto visible = 0.0;
      constexpr ASizeT Samples = 1024;
      for (ASizeT first = 0; first < Samples; first += Float8::SIZE) {
        Float8 xiX, xiY;
        sequencePoints2D(sequenceOffset2D(3), first, xiX, xiY);
        const auto samples = view.sample(xiX, xiY);
        Float3 directions[Float3x8::SIZE_SOA];
        alignas(YMM_ALIGNMENT) Float distances[Float8::SIZE];
        alignas(YMM_ALIGNMENT) Float solidAngles[Float8::SIZE];
        store(samples.directions, directions);
        store(samples.distances, distances);
        store(samples.solidAngles, solidAngles);
        for (ASizeT lane = 0; lane < Float8::SIZE; ++lane) {
          const auto direction = convert<Float4>(directions[lane]);
          if (light->form->glowsAt(zeroW(floor - light->position), direction, distances[lane], 1e-3f)) {
            visible += static_cast<double>(std::max(y(direction), Zero<Float>()) * solidAngles[lane]) / Samples;
          }
        }
      }
      Assert::IsTrue(visible < 0.9 * view.projectedSolidAngle, L"it hides a part", LINE_INFO());
      auto emitter = formEmitter(*light, scale);
      const auto lit = floorLighting(std::move(emitter), std::move(light), 1024).diffuse;
      Assert::AreEqual(visible, static_cast<double>(lit), 0.02 * visible, L"which lights nothing", LINE_INFO());
    }

    TEST_METHOD(probablyHiddenShapeLightsKeepTheirMean) {
      // a ring and a tube above a floor point, a ball in front of their middles, and lights below the floor, so that
      // the hits of diffuse rays take them for hidden and sample them only now and then: the same mean as everywhere
      // else
      const auto ring = [] {
        return formLight(std::make_shared<Torus>(0.2f), Float4(0.3f, 1.0f, 0.0f, 1.0f), Float3(0.4f, 0.4f, 0.4f));
      };
      const auto tube = [] {
        auto light = std::make_unique<LightInfo>();
        light->position = Float4(0.3f, 1.0f, 0.0f, 1.0f);
        light->emittance = RGBS(1.0f, 1.0f, 1.0f);
        light->shape = ShapeLightGeometry();
        light->shape->kind = ShapeLightKind::Tube;
        light->shape->axis = OneX<Float4>();
        light->shape->tangentU = OneZ<Float4>();
        light->shape->tangentV = OneY<Float4>();
        light->shape->radius = 0.1f;
        light->shape->halfLength = 0.5f;
        return light;
      };
      for (const auto isRing : {true, false}) {
        Scene scene{};
        scene.getSceneObjects().push_back(
            occluder(std::make_unique<Sphere>(), Float3(0.1f, 0.1f, 0.1f), Float3(0.15f, 0.0f, 0.0f))
        );
        scene.buildSceneGraph();
        scene.getLights().push_back(isRing ? ring() : tube());
        for (auto i = 0; i < 4; ++i) {
          auto below = isRing ? ring() : tube();
          below->position = Float4(0.0f, -2.0f, 0.0f, 1.0f);
          scene.getLights().push_back(std::move(below));
        }
        const auto context = scene.createSpectralContext(spectral::LAMBDA_MIN + 0.5f * spectral::LAMBDA_RANGE);
        SceneIntersection floor{};
        floor.vertex = Float4(0.0f, -1.0f, 0.0f, 1.0f);
        floor.surfaceNormal = OneY<Float4>();
        floor.smoothedNormal = OneY<Float4>();
        PerLightShadowCache::ShadowCacheType shadowCache(5);
        StatisticsCookie statistics{};
        constexpr UInt_32 Hits = 20000;
        const auto meanLighting = [&](const bool diffuseBounce, ASizeT &dark) {
          auto sum = 0.0;
          dark = 0;
          for (UInt_32 hit = 0; hit < Hits; ++hit) {
            Raytrace incident{
                RayCast{Ray{Float4(0.0f, 0.0f, -2.0f, 1.0f), normalize3(Float4(0.0f, -1.0f, 2.0f, 0.0f))},
                        Zero<Float4::VectorBoolType>(), Size2(0, 0), 100.0f},
                nullptr, 0, 1.0f, &context
            };
            incident.seed = deriveSeed(7, hit);
            incident.strataSeed = incident.seed;
            incident.diffuseBounce = diffuseBounce;
            const auto lighting = scene.sampleLighting(
                incident, Float4(1e-6f), 0.5f, brdf::SpecularFresnel(), floor, 2, 0, 0, shadowCache, statistics
            );
            const auto diffuse = horizontalSum(lighting.diffuse.data) / 8.0f;
            sum += static_cast<double>(diffuse);
            dark += diffuse > 0.0f ? 0 : 1;
          }
          return sum / Hits;
        };
        ASizeT darkDirectly = 0;
        ASizeT darkAtBounces = 0;
        const auto expected = meanLighting(false, darkDirectly);
        const auto atBounces = meanLighting(true, darkAtBounces);
        Assert::IsTrue(expected > 0.01, L"partly lit", LINE_INFO());
        Assert::AreEqual(expected, atBounces, 0.04 * expected, L"the same mean", LINE_INFO());
        Assert::IsTrue(darkAtBounces > darkDirectly + Hits / 4, L"left out now and then", LINE_INFO());
      }
    }

    TEST_METHOD(formLightHighlightIsTheIntegratedBRDF) {
      // forms in the floor point's reflection, 3 away: the shadow rays' highlight alone, and weighed against half as
      // many glossy rays plus their part, against the GGX BRDF integrated over the directions that meet them
      const std::shared_ptr<const Form> forms[] = {
          std::make_shared<RoundCone>(0.5f, 0.5f), std::make_shared<Torus>(0.2f), std::make_shared<Box>()
      };
      const auto reflection = normalize3(Float4(0.0f, 1.0f, 2.0f, 0.0f));
      const auto V = Float4(0.0f, y(reflection), -z(reflection), 0.0f);
      const auto floor = Float4(0.0f, -1.0f, 0.0f, 1.0f);
      constexpr ASizeT GlossyRays = 512;
      constexpr ASizeT ShadowRays = 1024;
      const auto scale = Float3(0.6f, 0.6f, 0.6f);
      for (const auto &form : forms) {
        const auto light = [&] { return formLight(form, oneW(floor + reflection * Float4(3.0f)), scale); };
        const auto lightInfo = light();
        const auto fromCenter = zeroW(floor - lightInfo->position);
        const auto distanceTo = [&](const Float4 &L) {
          const auto distance = lightInfo->form->distance(fromCenter, L);
          return distance < 1e6f ? distance : -1.0f;
        };
        for (const auto roughness : {0.1f, 0.4f}) {
          constexpr int Steps = 500;
          const auto versine = 1.0f - std::sqrt(1.0f - sqr(0.6f * std::sqrt(3.0f) / 3.0f));
          const auto frame = tangentFrame(reflection);
          auto reference = 0.0;
          for (auto i = 0; i < Steps; ++i) {
            const auto cosine = 1.0f - versine * (static_cast<Float>(i) + 0.5f) / Steps;
            const auto across = std::sqrt(1.0f - cosine * cosine);
            for (auto j = 0; j < Steps; ++j) {
              const auto turn = 2.0f * Pi<Float>() * (static_cast<Float>(j) + 0.5f) / Steps;
              const auto L = Float4(across * std::cos(turn), across * std::sin(turn), cosine, 0.0f) * frame;
              if (y(L) > 0.0f && distanceTo(L) > 0.0f) {
                reference += static_cast<double>(
                    brdf::evaluateGGX_DG(y(V), y(L), y(normalize3(V + L)), roughness) * y(L)
                );
              }
            }
          }
          const auto compensation = multipleScattering(y(V), roughness);
          reference *= 2.0 * std::numbers::pi * versine / (static_cast<double>(Steps) * Steps) * compensation;

          const auto alone =
              floorLighting(formEmitter(*lightInfo, scale), light(), ShadowRays, roughness, 1.0f).specular;
          const auto shadowPart =
              floorLighting(formEmitter(*lightInfo, scale), light(), ShadowRays, roughness, 1.0f, GlossyRays).specular;
          const auto glossy = glossyPart(*lightInfo, roughness, GlossyRays, ShadowRays, distanceTo);
          Assert::AreEqual(reference, static_cast<double>(alone), 0.04 * reference, L"shadow rays alone", LINE_INFO());
          Assert::IsTrue(shadowPart < alone, L"the glossy rays take a part", LINE_INFO());
          Assert::AreEqual(
              reference, shadowPart + glossy * compensation, 0.04 * reference, L"both parts", LINE_INFO()
          );
          // a rough approximation without samples
          const auto representative = floorLighting(nothing(), light(), 0, roughness, 1.0f).specular;
          Assert::IsTrue(
              representative > 0.1 * reference && representative < 2.5 * reference, L"without samples", LINE_INFO()
          );
        }
      }
    }

    TEST_METHOD(aMirroredHullAddsTheLightOfItsBounces) {
      // emitter 0.1, shutter 0.3, a grey mirror of 0.8: a pyramid by its mirror images (exact, up to 3 bounces) and
      // samples traced beyond them, a cone by traced samples; in a short hull and in a long one with many bounces
      for (const auto &[cone, length] : {std::pair{false, 1.0f}, std::pair{true, 1.0f}, std::pair{false, 4.0f},
                                         std::pair{true, 4.0f}}) {
        auto light = spotLight(2.0f, 0.1f);
        auto &spot = *light->spot;
        spot.length = length;
        if (!cone) {
          spot.emitterShape = SpotShape::Rectangle;
          spot.shutterShape = SpotShape::Rectangle;
        }
        spot.buildHull(Float4(0.8f, 0.8f, 0.8f, 0.0f));
        Assert::AreEqual(!cone, spot.mirrorImages(), L"images of flat walls", LINE_INFO());
        const auto expected = mirroredHullReference(cone, 0.1, 0.3, length, 0.8, 16);
        const auto direct = mirroredHullReference(cone, 0.1, 0.3, length, 0.8, 0);
        Assert::IsTrue(expected > 1.2 * direct, L"the bounces add light", LINE_INFO());
        const auto lit = floorLighting(nothing(), std::make_unique<LightInfo>(*light), 4096).diffuse;
        Assert::AreEqual(expected, static_cast<double>(lit), 0.03 * expected, L"with samples", LINE_INFO());
        // without samples the same points of the opening everywhere
        const auto whitted = floorLighting(nothing(), std::move(light), 0).diffuse;
        Assert::AreEqual(expected, static_cast<double>(whitted), 0.1 * expected, L"without samples", LINE_INFO());
      }
    }

    TEST_METHOD(aColouredGoboLightsAsAGelOfItsColour) {
      // a gobo of one colour all over against a gel of that colour, for an emitter with and without shadow rays and for
      // a point emitter
      const auto color = Float4(0.9f, 0.3f, 0.1f, 0.0f);
      auto image = std::make_unique<HDRImage>(Size2(2, 2));
      for (ASizeT index = 0; index < 4; ++index) {
        (*image)[index] = color;
      }
      const auto gobo = std::make_shared<const SpotGobo>(std::move(image));
      for (const auto &[radius, samples] : {std::pair{0.1f, ASizeT{16}}, std::pair{0.1f, ASizeT{0}},
                                            std::pair{0.0f, ASizeT{16}}}) {
        const auto lit = [&, emitterRadius = radius, sampleCount = samples](const bool gel, const bool mirrored) {
          auto light = spotLight(2.0f, emitterRadius);
          light->spot->gel = gel ? color : light->spot->gel;
          light->spot->gobo = gel ? nullptr : gobo;
          if (mirrored) {
            light->spot->buildHull(Float4(0.8f, 0.8f, 0.8f, 0.0f));
          }
          return floorLighting(nothing(), std::move(light), sampleCount);
        };
        for (const auto mirrored : {false, true}) {
          const auto gel = lit(true, mirrored);
          const auto shaped = lit(false, mirrored);
          Assert::IsTrue(gel.diffuse > 0.0f, L"lit", LINE_INFO());
          Assert::AreEqual(gel.diffuse, shaped.diffuse, 2e-3f * gel.diffuse, L"the gel's light", LINE_INFO());
        }
      }
    }

    TEST_METHOD(lightCutoffReadsTheImportanceNotTheVisibilityIndex) {
      // One of 64 glossy rays has the visibility index 1/64 but estimates the whole reflection (importance 1): the
      // light of 1/16 stays above its cutoff. A ray of the importance 1/64 has the cutoff 64/512 and skips it.
      const auto glossyRay = dimLightFor(1.0f / 64.0f, 1.0f);
      const auto dimRay = dimLightFor(1.0f / 64.0f, 1.0f / 64.0f);
      Assert::IsTrue(glossyRay > 0.01f, L"one of 64 glossy rays gets the dim light", LINE_INFO());
      Assert::AreEqual(0.0f, dimRay, 1e-6f, L"a ray that dim skips it", LINE_INFO());
    }

    TEST_METHOD(surfacesSeenFromInsideGetNoLightFromOutside) {
      // the floor point of floorLighting seen from below, whose shadow rays meet nothing
      const auto pointLight = [] {
        auto light = std::make_unique<LightInfo>();
        light->position = Float4(0.0f, 2.0f, 0.0f, 1.0f);
        light->emittance = RGBS(1.0f, 1.0f, 1.0f);
        return light;
      };
      const auto sphereLight = [&pointLight] {
        auto light = pointLight();
        light->radius = 0.5f;
        return light;
      };
      for (const auto fromInside : {false, true}) {
        const auto message = fromInside ? L"from inside" : L"from outside";
        std::unique_ptr<LightInfo> lights[] = {pointLight(), sphereLight(), squareLight(0.5f, 2.0f)};
        for (auto &light : lights) {
          const auto lighting = floorLighting(nothing(), std::move(light), 16, 0.5f, 0.04f, 0, fromInside);
          Assert::AreEqual(!fromInside, lighting.diffuse > 0.0f, message, LINE_INFO());
          Assert::AreEqual(!fromInside, lighting.specular > 0.0f, message, LINE_INFO());
        }
      }
    }

    TEST_METHOD(opaqueSphereCastsFullShadow) {
      Assert::AreEqual(0.0f, diffuseBelowSphere(Zero<Float4>(), RefractionIndices::Glass), 1e-6f, L"no light",
                       LINE_INFO());
    }

    TEST_METHOD(clearGlassSphereLetsTheFresnelTransmissionThrough) {
      // the shadow ray passes the sphere's center at normal incidence: (1 - R0)^2 with R0 = (0.5 / 2.5)^2 for glass
      const auto clear = diffuseBelowSphere(Float4(1e6f, 1e6f, 1e6f, 0.0f), 1.5f);
      const auto lit = diffuseBelowSphere(Float4(1e6f, 1e6f, 1e6f, 0.0f), RefractionIndices::Vacuum);
      Assert::IsTrue(lit > 0.0f, L"a vacuum sphere lets all light through", LINE_INFO());
      Assert::AreEqual(0.96f * 0.96f, clear / lit, 1e-3f, L"Fresnel transmission of entry and exit", LINE_INFO());
    }

    TEST_METHOD(diffusingGlassLetsWhatItsDiffusionLeavesPass) {
      // the shadow ray through a clear glass sphere of the diffusion 0.5: each face lets half pass
      const auto pointLightAbove = [] {
        auto light = std::make_unique<LightInfo>();
        light->position = Float4(0.0f, 2.0f, 0.0f, 1.0f);
        light->emittance = RGBS(1.0f, 1.0f, 1.0f);
        return light;
      };
      const auto glass = [](const Float diffusion) {
        auto object = occluder(std::make_unique<Sphere>(), Float3(0.5f, 0.5f, 0.5f), Float3(0.0f, 0.0f, 0.0f),
                               Float4(1e6f, 1e6f, 1e6f, 0.0f));
        object->setDiffusionShader(
            std::make_unique<Resources::ConstMaterialShader>(Float4(diffusion, diffusion, diffusion, 0.0f)));
        return object;
      };
      const auto clear = floorLighting(glass(0.0f), pointLightAbove()).diffuse;
      const auto diffusing = floorLighting(glass(0.5f), pointLightAbove()).diffuse;
      Assert::IsTrue(clear > 0.0f, L"lit", LINE_INFO());
      Assert::AreEqual(sqr(1.0f - 0.5f), diffusing / clear, 1e-3f, L"half at each face", LINE_INFO());
    }

    TEST_METHOD(diffuseBaseGetsWhatTheSpecularLobeLeavesAtTheLightsDirection) {
      // a point light 60 degrees off the floor's normal: a lobe of F0 0.04 above the diffuse base leaves it 1 - E of
      // the lobe's directional albedo at cos 60 (Kelemen and Szirmay-Kalos 2001)
      const auto pointLightAside = [] {
        auto light = std::make_unique<LightInfo>();
        light->position = Float4(0.0f, -1.0f, 0.0f, 1.0f) + Float4(0.866025f, 0.5f, 0.0f, 0.0f) * Float4(2.0f);
        light->emittance = RGBS(1.0f, 1.0f, 1.0f);
        return light;
      };
      const auto bare = floorLighting(nothing(), pointLightAside(), 16, 0.3f, 0.0f).diffuse;
      const auto coated = floorLighting(nothing(), pointLightAside(), 16, 0.3f, 0.04f).diffuse;
      const auto share = 1.0f - x1(opaqueLobe(0.04f).directionalAlbedo(0.5f, 0.3f));
      Assert::IsTrue(share < 0.99f, L"the lobe reflects a share", LINE_INFO());
      Assert::AreEqual(share, coated / bare, 1e-3f, L"what it leaves", LINE_INFO());
    }

    TEST_METHOD(pointLightIrradianceFallsAsTheInverseSquareOfTheDistance) {
      // a white point light straight above the floor point at the heights 1, 2 and 4
      const auto irradianceAt = [](const Float height) {
        auto light = std::make_unique<LightInfo>();
        light->position = Float4(0.0f, -1.0f + height, 0.0f, 1.0f);
        light->emittance = RGBS(1.0f, 1.0f, 1.0f);
        return floorLighting(nothing(), std::move(light)).diffuse;
      };
      const auto atOne = irradianceAt(1.0f);
      Assert::IsTrue(atOne > 0.5f, L"lit", LINE_INFO());
      Assert::AreEqual(atOne / 4.0f, irradianceAt(2.0f), 1e-5f * atOne, L"twice as far", LINE_INFO());
      Assert::AreEqual(atOne / 16.0f, irradianceAt(4.0f), 1e-5f * atOne, L"four times as far", LINE_INFO());
    }

    TEST_METHOD(directionalLightIrradianceIsItsEmittanceTimesTheCosine) {
      // a directional light's emittance is its irradiance on a surface facing it, the same everywhere: from 60 degrees
      // off the floor's normal it gives half of it
      const auto irradianceFrom = [](const Float4 &direction) {
        auto light = std::make_unique<LightInfo>();
        light->direction = direction;
        light->emittance = RGBS(1.0f, 1.0f, 1.0f);
        return floorLighting(nothing(), std::move(light)).diffuse;
      };
      const auto overhead = irradianceFrom(Float4(0.0f, 1.0f, 0.0f, 0.0f));
      const auto pointLight = [] {
        auto light = std::make_unique<LightInfo>();
        light->position = Float4(0.0f, 0.0f, 0.0f, 1.0f);
        light->emittance = RGBS(1.0f, 1.0f, 1.0f);
        return floorLighting(nothing(), std::move(light)).diffuse;
      }();
      Assert::AreEqual(pointLight, overhead, 1e-5f * overhead, L"as a point light of the intensity at 1", LINE_INFO());
      Assert::AreEqual(0.5f * overhead, irradianceFrom(Float4(0.866025f, 0.5f, 0.0f, 0.0f)), 1e-4f * overhead,
                       L"half from 60 degrees", LINE_INFO());
    }

    TEST_METHOD(directionalLightCastsSoftShadowsOfItsAngularSize) {
      // a sphere of radius 0.5 just beside the vertical over the floor point, a light straight above of the angular
      // radius 0.1: with samples, the point is in the penumbra; without, its single ray passes (a hard shadow)
      const auto lit = [](const ASizeT samples) {
        auto light = std::make_unique<LightInfo>();
        light->direction = Float4(0.0f, 1.0f, 0.0f, 0.0f);
        light->angularRadius = 0.1f;
        light->emittance = RGBS(1.0f, 1.0f, 1.0f);
        return floorLighting(
            occluder(std::make_unique<Sphere>(), Float3(0.5f, 0.5f, 0.5f), Float3(0.52f, 0.0f, 0.0f)),
            std::move(light), samples
        ).diffuse;
      };
      const auto unshadowed = [] {
        auto light = std::make_unique<LightInfo>();
        light->direction = Float4(0.0f, 1.0f, 0.0f, 0.0f);
        light->emittance = RGBS(1.0f, 1.0f, 1.0f);
        return floorLighting(nothing(), std::move(light)).diffuse;
      }();
      const auto penumbra = lit(64) / unshadowed;
      Assert::IsTrue(penumbra > 0.2f && penumbra < 0.8f, L"a penumbra", LINE_INFO());
      Assert::AreEqual(1.0f, lit(0) / unshadowed, 1e-5f, L"hard without samples", LINE_INFO());
    }

    TEST_METHOD(sphereLightCastsSoftShadows) {
      // seen from the floor point, the occluder of radius 0.25 covers 14.5 degrees around the light's center, the
      // light of radius 1 reaches out to 19.5 degrees: a penumbra
      const auto clear = Float4(1e6f, 1e6f, 1e6f, 0.0f);
      const auto lit = diffuseBelowSphere(clear, RefractionIndices::Vacuum, 0.25f, 1.0f);
      const auto penumbra = diffuseBelowSphere(Zero<Float4>(), RefractionIndices::Glass, 0.25f, 1.0f);
      const auto umbra = diffuseBelowSphere(Zero<Float4>(), RefractionIndices::Glass, 0.25f, 0.0f);
      Assert::AreEqual(0.0f, umbra, 1e-6f, L"a point light leaves a hard shadow", LINE_INFO());
      Assert::IsTrue(penumbra > 0.1f * lit && penumbra < 0.9f * lit, L"the sphere light is partly hidden",
                     LINE_INFO());
    }

    TEST_METHOD(sphereLightWithoutSamplesCastsHardShadows) {
      // one shadow ray to the light's nearest point, which the occluder hides
      const auto lit = diffuseBelowSphere(Float4(1e6f, 1e6f, 1e6f, 0.0f), RefractionIndices::Vacuum, 0.25f, 1.0f, 0);
      const auto shadowed = diffuseBelowSphere(Zero<Float4>(), RefractionIndices::Glass, 0.25f, 1.0f, 0);
      Assert::IsTrue(lit > 0.0f, L"lit without an occluder", LINE_INFO());
      Assert::AreEqual(0.0f, shadowed, 1e-6f, L"a hard shadow", LINE_INFO());
    }

    TEST_METHOD(absorbingGlassSphereDimsAlongTheChord) {
      // absorption length 1 along the chord of length 1 (the sphere's diameter): exp(-1), with white upsampled to about
      // 1 per wavelength
      const auto lit = diffuseBelowSphere(Float4(1e6f, 1e6f, 1e6f, 0.0f), RefractionIndices::Vacuum);
      const auto absorbed = diffuseBelowSphere(Float4(1.0f, 1.0f, 1.0f, 0.0f), RefractionIndices::Vacuum);
      Assert::AreEqual(0.3679f, absorbed / lit, 0.04f, L"Beer-Lambert over the chord", LINE_INFO());
    }
    TEST_METHOD(boxLightIrradianceIsItsFormFactor) {
      // unshadowed, every shadow ray reaches the light: the exact irradiance (BoxLightFaces_test checks it)
      const auto lit = floorLighting(nothing(), squareLight(0.5f, 2.0f));
      Assert::AreEqual(squareLightIrradiance(0.5f, 2.0f), lit.diffuse, 1e-3f * lit.diffuse, L"irradiance", LINE_INFO());
    }

    TEST_METHOD(whiteSurfaceUnderALightFillingItsHemisphereShowsTheLightsRadiance) {
      // a light of radiance 1 over the whole hemisphere of the floor point gives the irradiance pi, which a white
      // Lambert surface (diffusion / pi) reflects as radiance 1: no more light than arrives (white furnace)
      const auto lit = floorLighting(nothing(), squareLight(1000.0f, 2.0f));
      BRDFParameters parameters;
      parameters.surface.diffusion = spectral::Spectrum::constant(1.0f);
      parameters.lighting.diffuse = spectral::Spectrum::constant(lit.diffuse);
      Assert::AreEqual(Pi<Float>(), lit.diffuse, 1e-3f, L"irradiance", LINE_INFO());
      Assert::AreEqual(1.0f, x1(brdf::applyBRDF(parameters).data), 1e-3f, L"reflected radiance", LINE_INFO());
    }

    TEST_METHOD(distantBoxLightActsAsAPointLight) {
      // an area of 0.01 at a distance of 20: a point light of the intensity radiance * area
      const auto box = floorLighting(nothing(), squareLight(0.05f, 19.0f));
      auto point = std::make_unique<LightInfo>();
      point->position = Float4(0.0f, 19.0f, 0.0f, 1.0f);
      point->emittance = RGBS(0.01f, 0.01f, 0.01f);
      const auto pointLit = floorLighting(nothing(), std::move(point));
      Assert::AreEqual(pointLit.diffuse, box.diffuse, 1e-3f * pointLit.diffuse, L"far field", LINE_INFO());
    }

    TEST_METHOD(boxLightCastsSoftShadows) {
      // seen from the floor point, the light of half size 1 reaches out to 18.4 degrees at its edges' centers and
      // 25.2 degrees at its corners. An occluder of radius 0.25 covers 14.5 degrees around the vertical, one of radius
      // 0.5 covers 30 degrees.
      const auto lit = floorLighting(nothing(), squareLight(1.0f, 2.0f)).diffuse;
      const auto penumbra = floorLighting(sphereOccluder(0.25f), squareLight(1.0f, 2.0f)).diffuse;
      const auto umbra = floorLighting(sphereOccluder(0.5f), squareLight(1.0f, 2.0f)).diffuse;
      Assert::IsTrue(penumbra > 0.1f * lit && penumbra < 0.9f * lit, L"the light is partly hidden", LINE_INFO());
      Assert::AreEqual(0.0f, umbra, 1e-6f, L"the light is hidden", LINE_INFO());
    }

    TEST_METHOD(halfHiddenBoxLightIsHalfLit) {
      // a board over x < 0 (or x > 0) halfway up hides the half of the light that gives half the irradiance
      const auto board = [](const Float side) {
        return occluder(std::make_unique<Box>(), Float3(5.0f, 0.01f, 5.0f), Float3(5.0f * side, 0.5f, 0.0f));
      };
      for (const ASizeT samples : {ASizeT{64}, ASizeT{1024}}) {
        const auto left = floorLighting(board(-1.0f), squareLight(1.0f, 2.0f), samples).diffuse;
        const auto right = floorLighting(board(1.0f), squareLight(1.0f, 2.0f), samples).diffuse;
        const auto lit = floorLighting(nothing(), squareLight(1.0f, 2.0f), samples).diffuse;
        Assert::AreEqual(lit, left + right, 1e-4f * lit, L"the same rays: the halves add up", LINE_INFO());
        Assert::AreEqual(0.5f, left / lit, samples < 1024 ? 0.05f : 0.01f, L"half of the irradiance", LINE_INFO());
      }
    }

    TEST_METHOD(boxLightWithoutSamplesCastsHardShadows) {
      // one shadow ray to the light's nearest point, which the occluder hides; without it the exact irradiance
      const auto lit = floorLighting(nothing(), squareLight(1.0f, 2.0f), 0).diffuse;
      const auto shadowed = floorLighting(sphereOccluder(0.25f), squareLight(1.0f, 2.0f), 0).diffuse;
      Assert::AreEqual(squareLightIrradiance(1.0f, 2.0f), lit, 1e-3f * lit, L"irradiance", LINE_INFO());
      Assert::AreEqual(0.0f, shadowed, 1e-6f, L"a hard shadow", LINE_INFO());
    }

    TEST_METHOD(spotLightIrradianceIsItsFormFactor) {
      // unshadowed, every shadow ray reaches the emitter: the exact irradiance of the part seen through the shutter
      // (SpotLightPatch_test checks it), with and without samples
      for (const ASizeT samples : {ASizeT{16}, ASizeT{0}}) {
        const auto lit = floorLighting(nothing(), spotLight(2.0f), samples);
        Assert::AreEqual(spotLightIrradiance(*spotLight(2.0f)), lit.diffuse, 1e-3f * lit.diffuse, L"irradiance",
                         LINE_INFO());
      }
    }

    TEST_METHOD(pointEmitterSpotLightsLikeAPointLightInsideItsCone) {
      // on the axis, the emitter 3.5 above the floor point: a point light there
      const auto spot = floorLighting(nothing(), spotLight(3.0f, 0.0f));
      auto point = std::make_unique<LightInfo>();
      point->position = Float4(0.0f, 3.0f + 0.5f, 0.0f, 1.0f);
      point->emittance = RGBS(1.0f, 1.0f, 1.0f);
      const auto pointLit = floorLighting(nothing(), std::move(point));
      Assert::AreEqual(pointLit.diffuse, spot.diffuse, 1e-5f * pointLit.diffuse, L"inside the cone", LINE_INFO());
      Assert::AreEqual(pointLit.specular, spot.specular, 1e-5f * pointLit.specular, L"its highlight", LINE_INFO());

      // 3 to the side, the line from the emitter crosses the shutter's plane 0.33 off the axis, beyond its 0.3
      auto aside = spotLight(3.0f, 0.0f);
      aside->position = Float4(3.0f, 3.0f, 0.0f, 1.0f);
      Assert::AreEqual(0.0f, floorLighting(nothing(), std::move(aside)).diffuse, 0.0f, L"outside the cone",
                       LINE_INFO());
    }

    TEST_METHOD(tinyEmitterSpotLightsAsAPointEmitter) {
      // an emitter a ten-thousandth of its distance across: the point emitter's light, off the axis too (the floor
      // point 0.3 aside of it, inside the cone)
      for (const auto aside : {0.0f, 0.3f}) {
        auto tiny = spotLight(2.0f, 1e-4f);
        tiny->position = Float4(aside, 2.0f, 0.0f, 1.0f);
        tiny->emittance = RGBS(1e8f / Pi<Float>(), 1e8f / Pi<Float>(), 1e8f / Pi<Float>());
        auto point = spotLight(2.0f, 0.0f);
        point->position = tiny->position;
        const auto tinyLit = floorLighting(nothing(), std::move(tiny)).diffuse;
        const auto pointLit = floorLighting(nothing(), std::move(point)).diffuse;
        Assert::AreEqual(pointLit, tinyLit, 1e-3f * pointLit, L"the point emitter's light", LINE_INFO());
      }
    }

    TEST_METHOD(spotLightShadowRaysEndAtTheShutter) {
      // a sphere inside the hull, between the emitter and the shutter, doesn't shadow; one below the shutter does
      const auto inside = [] {
        return occluder(std::make_unique<Sphere>(), Float3(0.1f, 0.1f, 0.1f), Float3(0.0f, 2.25f, 0.0f));
      };
      for (const auto emitterRadius : {0.2f, 0.0f}) {
        const auto lit = floorLighting(nothing(), spotLight(2.0f, emitterRadius)).diffuse;
        Assert::IsTrue(lit > 0.0f, L"lit", LINE_INFO());
        Assert::AreEqual(lit, floorLighting(inside(), spotLight(2.0f, emitterRadius)).diffuse, 1e-6f * lit,
                         L"inside the hull", LINE_INFO());
        Assert::AreEqual(0.0f, floorLighting(sphereOccluder(0.25f), spotLight(2.0f, emitterRadius)).diffuse, 0.0f,
                         L"below the shutter", LINE_INFO());
      }
    }

    TEST_METHOD(spotLightsShineThroughTheirOwnOpening) {
      // the opening's glowing disc lies where the shadow rays end: wherever the floor point lies in the cone (2.1 wide
      // there), it doesn't shadow it
      for (const auto emitterRadius : {0.2f, 0.0f}) {
        for (auto step = 0; step < 256; ++step) {
          const auto position =
              Float4(static_cast<Float>(step) / 150.0f, 2.0f, static_cast<Float>(step % 16) / 15.0f, 1.0f);
          const auto light = [&] {
            auto spot = spotLight(2.0f, emitterRadius);
            spot->position = position;
            return spot;
          };
          auto opening = occluder(std::make_unique<Disc>(), Float3(0.3f, 0.3f, 0.3f), convert<Float3>(position));
          const auto lit = floorLighting(nothing(), light()).diffuse;
          Assert::IsTrue(lit > 0.0f, L"inside the cone", LINE_INFO());
          Assert::AreEqual(lit, floorLighting(std::move(opening), light()).diffuse, 1e-6f * lit,
                           L"through its opening", LINE_INFO());
        }
      }
    }

    TEST_METHOD(spotLightsDontLightTheirOwnLuminaire) {
      // the back of the opening, in the shutter's plane, faces the emitter: lit as a surface, unlit as the spot's own
      // glowing object (its light leaves through the opening only); a point emitter's in the lanes as well
      for (const auto emitterRadius : {0.2f, 0.0f}) {
        Scene scene{};
        auto opening = std::make_unique<SceneObject>("opening");
        opening->setForm(std::make_unique<Sphere>());
        opening->translate(Float3(5.0f, 5.0f, 5.0f));
        const auto *openingObject = opening.get();
        scene.getSceneObjects().push_back(std::move(opening));
        scene.buildSceneGraph();
        scene.getLights().push_back(spotLight(2.0f, emitterRadius));
        const auto *light = scene.getLights().front().get();

        const auto context = scene.createSpectralContext(spectral::LAMBDA_MIN + 0.5f * spectral::LAMBDA_RANGE);
        SceneIntersection back{};
        back.vertex = light->position + light->spot->axis * 1e-6f;
        back.surfaceNormal = -light->spot->axis;
        back.smoothedNormal = back.surfaceNormal;
        const auto direction = normalize3(Float4(0.3f, -1.0f, 0.2f, 0.0f));
        back.smoothedNdotI = Float4(dot3(back.smoothedNormal, direction));
        const Raytrace incident{
            RayCast{Ray{back.vertex - direction, direction}, Zero<Float4::VectorBoolType>(), Size2(0, 0), 100.0f},
            nullptr, 0, 1.0f, &context
        };
        PerLightShadowCache::ShadowCacheType shadowCache(1);
        StatisticsCookie statistics{};
        const auto lit = [&] {
          return horizontalSum(scene.sampleLighting(incident, Float4(1e-6f), 0.5f, brdf::SpecularFresnel(), back, 16,
                                                    0, 0, shadowCache, statistics)
                                   .diffuse.data);
        };
        back.object = openingObject;
        const auto asASurface = lit();
        dynamic_cast<SceneObject &>(*scene.getSceneObjects().front()).setLightEmitter(light);
        const auto asItsOwn = lit();
        Assert::IsTrue(asASurface > 0.0f, L"another object there is lit", LINE_INFO());
        Assert::AreEqual(0.0f, asItsOwn, L"its own opening isn't", LINE_INFO());
      }
    }

    TEST_METHOD(spotLightCastsSoftShadows) {
      // from the floor point, the emitter of radius 0.2 at 3.5 covers 3.3 degrees around the vertical; a sphere of
      // radius 0.03 at the distance 1 covers 1.7 degrees
      const auto lit = floorLighting(nothing(), spotLight(2.0f)).diffuse;
      const auto penumbra = floorLighting(sphereOccluder(0.03f), spotLight(2.0f)).diffuse;
      Assert::IsTrue(penumbra > 0.1f * lit && penumbra < 0.9f * lit, L"the emitter is partly hidden", LINE_INFO());
      // without samples, the one ray to the centroid is hidden: a hard shadow
      Assert::AreEqual(0.0f, floorLighting(sphereOccluder(0.03f), spotLight(2.0f), 0).diffuse, 0.0f, L"hard shadow",
                       LINE_INFO());
    }

    TEST_METHOD(honeycombDimsTheSpotLightTowardsItsCutoff) {
      // the emitter's rim lies 3.3 degrees off the vertical: a cutoff of 5 degrees passes 35 % there along the cells'
      // sides, all of it at the center, about half of the light in all
      const auto lit = floorLighting(nothing(), spotLight(2.0f)).diffuse;
      const auto honeycomb = floorLighting(nothing(), spotLight(2.0f, 0.2f, 1.0f / std::tan(0.0873f))).diffuse;
      Assert::IsTrue(honeycomb > 0.3f * lit && honeycomb < 0.8f * lit, L"dimmed", LINE_INFO());
      const auto wide = floorLighting(nothing(), spotLight(2.0f, 0.2f, 1e-6f)).diffuse;
      Assert::AreEqual(lit, wide, 1e-4f * lit, L"a cutoff near 90 degrees passes all", LINE_INFO());
    }

    TEST_METHOD(roughSurfacesGetTheSpotLightsHighlight) {
      const auto rough = floorLighting(nothing(), spotLight(2.0f), 16, 0.3f, 0.04f);
      const auto single = floorLighting(nothing(), spotLight(2.0f), 0, 0.3f, 0.04f);
      Assert::IsTrue(rough.specular > 0.0f, L"a rough surface gets a highlight", LINE_INFO());
      Assert::IsTrue(single.specular > 0.0f, L"also without samples", LINE_INFO());
    }

    TEST_METHOD(spotLightHighlightWithGlossyRaysIsTheIntegratedBRDF) {
      // an emitter of radius 0.6 2.2 along the reflection, behind a shutter of radius 0.7 (0.23 sr): the shadow rays'
      // highlight alone, and weighed against 16 glossy rays that see the emitter through the opening plus their part,
      // integrate the BRDF over the part of the emitter seen through the shutter
      for (const auto roughness : {0.05f, 0.3f}) {
        constexpr ASizeT GlossyRays = 16;
        constexpr ASizeT ShadowRays = 1024;
        const auto light = [] { return spotLightInReflection(2.0f, 0.6f, 0.7f, 0.2f); };
        const auto compensation = multipleScattering(1.0f / std::sqrt(5.0f), roughness);
        const auto reference = spotLightHighlightReference(*light(), roughness) * compensation;
        const auto alone = floorLighting(nothing(), light(), ShadowRays, roughness, 1.0f).specular;
        const auto shadowPart = floorLighting(nothing(), light(), ShadowRays, roughness, 1.0f, GlossyRays).specular;
        const auto lightInfo = light();
        const auto glossy = glossyPart(*lightInfo, roughness, GlossyRays, ShadowRays, [&lightInfo](const Float4 &L) {
          return distanceToOpening(*lightInfo, L);
        });
        Assert::AreEqual(reference, static_cast<double>(alone), 0.03 * reference, L"shadow rays alone", LINE_INFO());
        Assert::IsTrue(shadowPart < alone, L"the glossy rays take a part", LINE_INFO());
        Assert::AreEqual(reference, shadowPart + glossy * compensation, 0.03 * reference, L"both parts", LINE_INFO());
      }
    }

    TEST_METHOD(roughSurfacesGetTheBoxLightsHighlight) {
      const auto rough = floorLighting(nothing(), squareLight(1.0f, 2.0f), 16, 0.3f, 0.04f);
      const auto mirror = floorLighting(nothing(), squareLight(1.0f, 2.0f), 16, 0.01f, 0.04f);
      Assert::IsTrue(rough.specular > 0.0f, L"a rough surface gets a highlight", LINE_INFO());
      Assert::AreEqual(0.0f, mirror.specular, 1e-9f, L"a mirror reflects the emitter instead", LINE_INFO());
    }

    TEST_METHOD(boxLightHighlightIsTheIntegratedBRDF) {
      // the floor point's reflection (0, 1, 2) / sqrt(5) meets the plane y = 2 at z = 6: a light of 2 x 2 there, and
      // one off to the side of the reflection. The reference integrates the GGX BRDF (F = 1) over the light's area,
      // times the compensation of the multiple scattering between the microfacets.
      const auto direction = normalize3(Float4(0.0f, -1.0f, 2.0f, 0.0f));
      const auto V = -direction;
      for (const auto lightZ : {6.0f, 0.0f}) {
        for (const auto roughness : {0.2f, 0.5f}) {
          const auto light = [lightZ] {
            auto value = std::make_unique<LightInfo>();
            value->position = Float4(0.0f, 2.0f, lightZ, 1.0f);
            value->emittance = RGBS(1.0f, 1.0f, 1.0f);
            value->halfExtents = Float4(1.0f, 0.0f, 1.0f, 0.0f);
            value->emittingFaces = LightInfo::faceBit(1, false);
            return value;
          };
          const auto sampled = floorLighting(nothing(), light(), 64, roughness, 1.0f).specular;
          const auto representative = floorLighting(nothing(), light(), 0, roughness, 1.0f).specular;

          constexpr int Steps = 400;
          auto reference = 0.0;
          for (auto i = 0; i < Steps; ++i) {
            for (auto j = 0; j < Steps; ++j) {
              const auto toPoint =
                  Float4(-1.0f + (2.0f * i + 1.0f) / Steps, 3.0f, lightZ - 1.0f + (2.0f * j + 1.0f) / Steps, 0.0f);
              const auto distanceSquared = dot3(toPoint, toPoint);
              const auto L = toPoint / std::sqrt(distanceSquared);
              const auto H = normalize3(V + L);
              const auto NoL = y(L);
              // the cosine at the light is NoL too
              reference += static_cast<double>(brdf::evaluateGGX_DG(y(V), NoL, y(H), roughness)) * NoL * NoL
                           / distanceSquared;
            }
          }
          reference *= 4.0 / (static_cast<double>(Steps) * Steps) * multipleScattering(y(V), roughness);
          Assert::AreEqual(reference, static_cast<double>(sampled), 0.05 * reference, L"64 rays", LINE_INFO());
          // the representative point (Karis 2013) without samples is a rough approximation for so large a light
          Assert::IsTrue(
              representative > 0.25 * reference && representative < 2.0 * reference, L"without samples", LINE_INFO()
          );
        }
      }
    }

    TEST_METHOD(boxLightHighlightWithGlossyRaysIsTheIntegratedBRDF) {
      // the shadow rays' highlight, weighed against 4 glossy rays, plus the glossy rays' weighed part: the integrated
      // BRDF of boxLightHighlightIsTheIntegratedBRDF, also for a lobe much narrower than the light
      const auto direction = normalize3(Float4(0.0f, -1.0f, 2.0f, 0.0f));
      const auto V = -direction;
      for (const auto roughness : {0.05f, 0.2f}) {
        const auto light = [] {
          auto value = std::make_unique<LightInfo>();
          value->position = Float4(0.0f, 2.0f, 6.0f, 1.0f);
          value->emittance = RGBS(1.0f, 1.0f, 1.0f);
          value->halfExtents = Float4(1.0f, 0.0f, 1.0f, 0.0f);
          value->emittingFaces = LightInfo::faceBit(1, false);
          return value;
        };
        constexpr ASizeT GlossyRays = 4;
        constexpr ASizeT ShadowRays = 1024;
        const auto shadowPart = floorLighting(nothing(), light(), ShadowRays, roughness, 1.0f, GlossyRays).specular;
        const auto alone = floorLighting(nothing(), light(), ShadowRays, roughness, 1.0f).specular;
        const auto lightInfo = light();
        const auto glossy = glossyPart(*lightInfo, roughness, GlossyRays, ShadowRays, [](const Float4 &L) {
          // the plane y = 2, 3 above the floor point, within the square
          const auto distance = 3.0f / y(L);
          const auto hit = L * distance;
          return std::abs(x(hit)) <= 1.0f && std::abs(z(hit) - 6.0f) <= 1.0f ? distance : -1.0f;
        });

        constexpr int Steps = 400;
        auto reference = 0.0;
        for (auto i = 0; i < Steps; ++i) {
          for (auto j = 0; j < Steps; ++j) {
            const auto toPoint =
                Float4(-1.0f + (2.0f * i + 1.0f) / Steps, 3.0f, 5.0f + (2.0f * j + 1.0f) / Steps, 0.0f);
            const auto distanceSquared = dot3(toPoint, toPoint);
            const auto L = toPoint / std::sqrt(distanceSquared);
            const auto NoL = y(L);
            reference += static_cast<double>(brdf::evaluateGGX_DG(y(V), NoL, y(normalize3(V + L)), roughness)) * NoL
                         * NoL / distanceSquared;
          }
        }
        // both with the multiple scattering between the microfacets compensated
        const auto compensation = multipleScattering(y(V), roughness);
        reference *= 4.0 / (static_cast<double>(Steps) * Steps) * compensation;
        Assert::IsTrue(shadowPart < alone, L"the glossy rays take a part", LINE_INFO());
        Assert::AreEqual(reference, shadowPart + glossy * compensation, 0.03 * reference, L"both parts", LINE_INFO());
      }
    }

    TEST_METHOD(sphereLightHighlightIsTheIntegratedBRDF) {
      // a sphere light of radius 0.5, 3 away along the reflection: the shadow rays' highlight alone, and weighed
      // against 4 glossy rays plus their part, integrate the BRDF over the sphere's solid angle
      for (const auto roughness : {0.05f, 0.3f}) {
        constexpr ASizeT GlossyRays = 4;
        constexpr ASizeT ShadowRays = 1024;
        // with the multiple scattering between the microfacets compensated, at the view direction (0, 1, -2) / sqrt(5)
        const auto compensation = multipleScattering(1.0f / std::sqrt(5.0f), roughness);
        const auto reference =
            sphereLightHighlightReference(*sphereLightInReflection(0.5f, 3.0f), roughness) * compensation;
        const auto alone =
            floorLighting(nothing(), sphereLightInReflection(0.5f, 3.0f), ShadowRays, roughness, 1.0f).specular;
        const auto shadowPart =
            floorLighting(nothing(), sphereLightInReflection(0.5f, 3.0f), ShadowRays, roughness, 1.0f, GlossyRays)
                .specular;
        const auto light = sphereLightInReflection(0.5f, 3.0f);
        const auto glossy = glossyPart(*light, roughness, GlossyRays, ShadowRays, [&light](const Float4 &L) {
          return distanceToSphere(*light, L);
        });
        Assert::AreEqual(reference, static_cast<double>(alone), 0.03 * reference, L"shadow rays alone", LINE_INFO());
        Assert::AreEqual(reference, shadowPart + glossy * compensation, 0.03 * reference, L"both parts", LINE_INFO());
      }
    }

    TEST_METHOD(lightPointDensityOfABoxFaceIsPerSolidAngle) {
      // the square of 2 x 2 3 above the floor point, all above its horizon: the area density 1/4 per solid angle
      const auto light = squareLight(1.0f, 2.0f);
      const auto toPoint = Float4(0.3f, 3.0f, -0.2f, 0.0f);
      const auto distance = length3(toPoint);
      const auto [density, radiance] = densityAt(*light, floorPoint(), toPoint);
      Assert::IsTrue(density.emits, L"the face emits towards the point", LINE_INFO());
      Assert::AreEqual(distance * distance / (3.0f / distance * 4.0f), density.pdf, 1e-4f, L"density", LINE_INFO());
      Assert::AreEqual(1.0f, radiance, 1e-3f, L"the light's radiance", LINE_INFO());
    }

    TEST_METHOD(lightPointDensityOfANonEmittingFaceIsNoLight) {
      // a box of 2 x 1 x 2 whose bottom face (y = 1.5) emits: its side x = 1 seen from the floor point doesn't
      auto light = squareLight(1.0f, 2.0f);
      light->halfExtents = Float4(1.0f, 0.5f, 1.0f, 0.0f);
      const auto bottom = densityAt(*light, floorPoint(), Float4(0.2f, 2.5f, 0.1f, 0.0f)).density;
      const auto side = densityAt(*light, floorPoint(), Float4(1.0f, 3.0f, 0.2f, 0.0f)).density;
      Assert::IsTrue(bottom.emits && bottom.pdf > 0.0f, L"the bottom face", LINE_INFO());
      Assert::IsFalse(side.emits, L"the side face", LINE_INFO());
    }

    TEST_METHOD(lightPointDensityOfASphereLightIsItsCapsDensity) {
      // above the horizon the cap's density, also where the horizon cuts the sphere (its center below the horizon);
      // a sphere entirely below the horizon has no shadow rays
      const auto floor = floorPoint();
      const auto above = sphereLightInReflection(0.5f, 3.0f);
      const auto toPoint = SphereLightCap(*above, floor.vertex).samplePoint(Float4(0.3f, 0.6f, 0.0f, 0.0f));
      const auto [density, radiance] = densityAt(*above, floor, toPoint);
      Assert::IsTrue(density.emits, L"the sphere emits", LINE_INFO());
      Assert::AreEqual(SphereLightCap(*above, floor.vertex).solidAnglePdf(toPoint), density.pdf, 1e-6f, L"density",
                       LINE_INFO());
      Assert::AreEqual(1.0f, radiance, 1e-3f, L"the intensity over the cross section", LINE_INFO());

      auto cut = sphereLightInReflection(0.5f, 3.0f);
      cut->position = Float4(0.0f, -1.2f, 3.0f, 1.0f);
      const auto onCut = Float4(0.0f, -1.2f, 3.0f, 1.0f) + normalize3(Float4(0.0f, 0.4f, -1.0f, 0.0f)) * 0.5f;
      const auto cutDensity = densityAt(*cut, floor, onCut - floor.vertex).density;
      Assert::IsTrue(cutDensity.emits, L"the cut sphere emits", LINE_INFO());
      Assert::AreEqual(SphereLightCap(*cut, floor.vertex).solidAnglePdf(onCut - floor.vertex), cutDensity.pdf, 1e-6f,
                       L"and is sampled", LINE_INFO());

      auto below = sphereLightInReflection(0.5f, 3.0f);
      below->position = Float4(0.0f, -2.0f, 3.0f, 1.0f);
      const auto onBelow = Float4(0.0f, -2.0f, 3.0f, 1.0f) + normalize3(Float4(0.0f, 0.4f, -1.0f, 0.0f)) * 0.5f;
      const auto hidden = densityAt(*below, floor, onBelow - floor.vertex).density;
      Assert::IsTrue(hidden.emits, L"the sphere below still emits", LINE_INFO());
      Assert::AreEqual(0.0f, hidden.pdf, L"but isn't sampled", LINE_INFO());
    }

    TEST_METHOD(lightPointDensityOfASpotsOpeningIsItsEmitterSeenThroughIt) {
      // through the opening's center the emitter's center, 0.5 further along the axis: the density over the part's
      // area in the opening per solid angle; through its rim (0.29 off the center) the black hull, the emitter's radius
      // 0.2 lying within 0.31 there
      const auto light = spotLightInReflection();
      const auto floor = floorPoint();
      const auto &spot = *light->spot;
      const auto toCenter = light->position - floor.vertex;
      const auto [density, radiance] = densityAt(*light, floor, toCenter);
      const SpotLightPatch patch(*light, floor.vertex, floor.smoothedNormal);
      const auto toOpening = length3(toCenter);
      Assert::IsTrue(density.emits, L"the opening emits", LINE_INFO());
      Assert::AreEqual(toOpening * toOpening / patch.area, density.pdf, 1e-4f * density.pdf, L"density", LINE_INFO());
      Assert::AreEqual(1.0f, radiance, 1e-3f, L"the emitter's radiance", LINE_INFO());

      const auto [rim, rimRadiance] = densityAt(*light, floor, toCenter + spot.tangentU * 0.29f);
      Assert::IsTrue(rim.emits, L"the rim is the opening's", LINE_INFO());
      Assert::AreEqual(0.0f, rim.pdf, L"not sampled", LINE_INFO());
      Assert::AreEqual(0.0f, rimRadiance, L"black", LINE_INFO());

      Assert::IsFalse(densityAt(*light, floor, toCenter + spot.tangentU * 0.5f).density.emits, L"beside the opening",
                      LINE_INFO());
      Assert::IsFalse(densityAt(*light, floor, toCenter * 0.9f).density.emits, L"in front of it", LINE_INFO());

      auto honeycomb = spotLightInReflection();
      honeycomb->spot->honeycombSlope = 2.0f;
      const auto toSide = toCenter + spot.tangentV * 0.1f;
      Assert::AreEqual(honeycomb->spot->transmission(-normalize3(toSide)) * densityAt(*light, floor, toSide).radiance,
                       densityAt(*honeycomb, floor, toSide).radiance, 1e-5f, L"the honeycomb's transmission",
                       LINE_INFO());
    }

    TEST_METHOD(lightPointDensityOfAPointOffTheLightIsNoLight) {
      // an emitter that doesn't match its light (moved away from it) isn't the light
      const auto floor = floorPoint();
      const auto light = sphereLightInReflection(0.5f, 3.0f);
      const auto onSphere = SphereLightCap(*light, floor.vertex).samplePoint(Float4(0.3f, 0.6f, 0.0f, 0.0f));
      Assert::IsTrue(densityAt(*light, floor, onSphere).density.emits, L"on the sphere", LINE_INFO());
      Assert::IsFalse(densityAt(*light, floor, onSphere * 0.9f).density.emits, L"in front of it", LINE_INFO());
    }

    TEST_METHOD(lightPointDensityIsZeroWhereTheShadowRaysDontSampleTheHighlight) {
      // below the cutoff, and seen from inside the object, sampleLighting adds no highlight of the light: the glossy
      // rays take the whole weight
      const auto floor = floorPoint();
      const auto sphere = sphereLightInReflection(0.5f, 3.0f);
      const auto onSphere = SphereLightCap(*sphere, floor.vertex).samplePoint(Float4(0.3f, 0.6f, 0.0f, 0.0f));
      const auto square = squareLight(1.0f, 2.0f);
      const auto onSquare = Float4(0.3f, 3.0f, -0.2f, 0.0f);
      Assert::IsTrue(densityAt(*sphere, floor, onSphere).density.pdf > 0.0f, L"sampled", LINE_INFO());
      Assert::AreEqual(0.0f, densityAt(*sphere, floor, onSphere, 1e3f).density.pdf, L"sphere below the cutoff",
                       LINE_INFO());
      Assert::AreEqual(0.0f, densityAt(*square, floor, onSquare, 1e3f).density.pdf, L"box below the cutoff",
                       LINE_INFO());

      auto inside = floor;
      inside.smoothedNdotI = -floor.smoothedNdotI;
      Assert::AreEqual(0.0f, densityAt(*sphere, inside, onSphere).density.pdf, L"sphere from inside", LINE_INFO());
      Assert::AreEqual(0.0f, densityAt(*square, inside, onSquare).density.pdf, L"box from inside", LINE_INFO());
    }

    TEST_METHOD(sphereLightIrradianceIsExactWhereTheHorizonCutsIt) {
      // a sphere light of radiance 1 and radius 0.5 at the horizontal distance 1 from the floor point, its center 0.3,
      // 0.1, 0 and -0.2 above the horizon, and at the horizontal distance 0.6 and 0.2 above: its exact form factor
      // (Snyder 1996), with shadow rays and with one
      const auto radius = 0.5f;
      for (const auto [horizontal, height] : {std::pair{1.0f, 0.3f}, std::pair{1.0f, 0.1f}, std::pair{1.0f, 0.0f},
                                              std::pair{1.0f, -0.2f}, std::pair{0.6f, 0.2f}}) {
        const auto toCenter = Float4(horizontal, height, 0.0f, 0.0f);
        const auto light = [&] {
          auto value = std::make_unique<LightInfo>();
          value->position = Float4(0.0f, -1.0f, 0.0f, 1.0f) + toCenter;
          value->emittance = RGBS(zeroW(Float4(Pi<Float>() * radius * radius)));
          value->radius = radius;
          return value;
        };
        const auto reference = sphereIrradianceReference(toCenter, radius);
        Assert::IsTrue(reference > 0.01, L"part of the sphere above the horizon", LINE_INFO());
        const auto sampled = static_cast<double>(floorLighting(nothing(), light(), 16).diffuse);
        const auto single = static_cast<double>(floorLighting(nothing(), light(), 0).diffuse);
        Assert::AreEqual(reference, sampled, 1e-3 * reference, L"with shadow rays", LINE_INFO());
        Assert::AreEqual(reference, single, 1e-3 * reference, L"with one", LINE_INFO());
      }
      // all of it below the horizon
      auto below = std::make_unique<LightInfo>();
      below->position = Float4(1.0f, -1.6f, 0.0f, 1.0f);
      below->emittance = RGBS(zeroW(Float4(Pi<Float>() * radius * radius)));
      below->radius = radius;
      Assert::AreEqual(0.0f, floorLighting(nothing(), std::move(below), 16).diffuse, L"below", LINE_INFO());
    }

    TEST_METHOD(sphereLightIrradianceIsExactAboveTheHorizon) {
      // a sphere light of radiance 1 close by (center 1.41 away, radius 0.9), entirely above the floor point's
      // horizon: the light from its center, of the intensity pi r^2 with quadratic falloff, is its exact irradiance
      const auto radius = 0.9f;
      auto light = std::make_unique<LightInfo>();
      light->position = Float4(1.0f, 0.0f, 0.0f, 1.0f);
      light->emittance = RGBS(zeroW(Float4(Pi<Float>() * radius * radius)));
      light->radius = radius;
      const auto lit = floorLighting(nothing(), std::move(light)).diffuse;

      // the integral of the cosine over the sphere's solid angle, in polar coordinates around its center w
      const auto distance = std::sqrt(2.0);
      const auto maxAngle = std::asin(radius / distance);
      const auto wy = 1.0 / distance;
      const auto vy = 1.0 / distance; // v = w x u with u = z
      constexpr int Steps = 1000;
      auto irradiance = 0.0;
      for (auto i = 0; i < Steps; ++i) {
        const auto angle = maxAngle * (i + 0.5) / Steps;
        for (auto j = 0; j < Steps; ++j) {
          const auto around = 2.0 * Pi<double>() * (j + 0.5) / Steps;
          const auto cosine = std::cos(angle) * wy - std::sin(angle) * std::sin(around) * vy;
          irradiance += std::max(cosine, 0.0) * std::sin(angle);
        }
      }
      irradiance *= maxAngle / Steps * 2.0 * Pi<double>() / Steps;
      Assert::AreEqual(irradiance, static_cast<double>(lit), 1e-3 * irradiance, L"exact irradiance", LINE_INFO());
    }

    // The irradiance of a sphere of radiance 1 and the radius at toCenter from the floor point (normal y): the integral
    // of the cosine above the horizon over the sphere's solid angle, in polar coordinates around the direction to its
    // center
    static double sphereIrradianceReference(const Float4 &toCenter, const Float radius) {
      const auto distance = static_cast<double>(length3(toCenter));
      const auto w = normalize3(toCenter);
      const auto u = normalize3(cross3(w, Float4(0.0f, 0.0f, 1.0f, 0.0f)));
      const auto v = cross3(w, u);
      const auto maxAngle = std::asin(radius / distance);
      constexpr int Steps = 1000;
      auto irradiance = 0.0;
      for (auto i = 0; i < Steps; ++i) {
        const auto angle = maxAngle * (i + 0.5) / Steps;
        for (auto j = 0; j < Steps; ++j) {
          const auto around = 2.0 * Pi<double>() * (j + 0.5) / Steps;
          const auto cosine = std::cos(angle) * y(w)
                              + std::sin(angle) * (std::cos(around) * y(u) + std::sin(around) * y(v));
          irradiance += std::max(cosine, 0.0) * std::sin(angle);
        }
      }
      return irradiance * maxAngle / Steps * 2.0 * Pi<double>() / Steps;
    }

    // The lighting of floorPoint under a grid of 5 x 5 point lights of different colours and heights above it, with up
    // to pointLightSamples picks among them (0: every light), for each of the seeds of the incident ray. Returns the
    // diffuse and the specular lighting averaged over the seeds and the wavelengths.
    static std::pair<Float, Float> manyLightsLighting(const ASizeT pointLightSamples, const UInt_32 seeds) {
      Scene scene{};
      auto aside = std::make_unique<SceneObject>("sphere aside");
      aside->setForm(std::make_unique<Sphere>());
      aside->translate(Float3(9.0f, 0.0f, 0.0f));
      scene.getSceneObjects().push_back(std::move(aside));
      scene.buildSceneGraph();
      for (auto i = 0; i < 25; ++i) {
        auto light = std::make_unique<LightInfo>();
        const auto column = static_cast<Float>(i % 5 - 2);
        const auto row = static_cast<Float>(i / 5 - 2);
        light->position = Float4(column, 1.0f + 0.1f * static_cast<Float>(i), row, 1.0f);
        light->emittance = RGBS(0.2f + 0.04f * static_cast<Float>(i), 0.5f, 1.2f - 0.04f * static_cast<Float>(i));
        scene.getLights().push_back(std::move(light));
      }

      const auto context = scene.createSpectralContext(spectral::LAMBDA_MIN + 0.5f * spectral::LAMBDA_RANGE);
      const auto floor = floorPoint();
      PerLightShadowCache::ShadowCacheType shadowCache(25);
      StatisticsCookie statistics{};
      auto diffuse = Zero<Float>();
      auto specular = Zero<Float>();
      for (auto seed = 0u; seed < seeds; ++seed) {
        const Raytrace incident{
            RayCast{Ray{Float4(0.0f, 0.0f, -2.0f, 1.0f), normalize3(Float4(0.0f, -1.0f, 2.0f, 0.0f))},
                    Zero<Float4::VectorBoolType>(), Size2(0, 0), 100.0f},
            nullptr, 1, 1.0f, &context, seed
        };
        const auto lighting = scene.sampleLighting(
            incident, Float4(1e-6f), 0.5f, opaqueLobe(0.04f), floor, 16, 0, pointLightSamples,
            shadowCache, statistics
        );
        diffuse += horizontalSum(lighting.diffuse.data) / 8.0f;
        specular += horizontalSum(lighting.specular.data) / 8.0f;
      }
      return {diffuse / static_cast<Float>(seeds), specular / static_cast<Float>(seeds)};
    }

  public:
    TEST_METHOD(pointLightPicksAverageToEveryLightsLighting) {
      // 4 picks among 25 lights: unbiased, the diffuse light and the highlights
      const auto [diffuse, specular] = manyLightsLighting(0, 1);
      const auto [pickedDiffuse, pickedSpecular] = manyLightsLighting(4, 4096);
      Assert::IsTrue(specular > 0.0f, L"highlights", LINE_INFO());
      Assert::AreEqual(diffuse, pickedDiffuse, 0.01f * diffuse, L"diffuse", LINE_INFO());
      Assert::AreEqual(specular, pickedSpecular, 0.02f * specular, L"specular", LINE_INFO());
      // a single seed picks: its highlights differ (its diffuse light doesn't: the picks follow the unshadowed diffuse
      // light, whose estimate is exact without shadows)
      const auto [oneDiffuse, oneSpecular] = manyLightsLighting(4, 1);
      Assert::IsTrue(std::abs(oneSpecular - specular) > 1e-2f * specular, L"sampled", LINE_INFO());
      Assert::AreEqual(diffuse, oneDiffuse, 1e-4f * diffuse, L"diffuse of one seed", LINE_INFO());
    }

    TEST_METHOD(pointLightPicksTakeEveryLightWhereThereAreNoMore) {
      const auto [diffuse, specular] = manyLightsLighting(0, 1);
      const auto [pickedDiffuse, pickedSpecular] = manyLightsLighting(25, 1);
      Assert::AreEqual(diffuse, pickedDiffuse, L"diffuse", LINE_INFO());
      Assert::AreEqual(specular, pickedSpecular, L"specular", LINE_INFO());
    }
  };
}
