#include "raytracing_tests.h"

#include "../common/TempFile.h"

#include <raytracing/common/float_array.h>
#include <raytracing/common/RefractionIndices.h>
#include <raytracing/common/StatisticsCookie.h>
#include <raytracing/geometry/forms/Box.h>
#include <raytracing/geometry/forms/CappedCone.h>
#include <raytracing/geometry/forms/RoundBox.h>
#include <raytracing/geometry/forms/Disc.h>
#include <raytracing/geometry/forms/RoundCone.h>
#include <raytracing/geometry/forms/Sphere.h>
#include <raytracing/geometry/forms/Torus.h>
#include <raytracing/geometry/forms/csg/CSGNode.h>
#include <raytracing/scene/Resources.h>
#include <raytracing/scene/Scene.h>
#include <raytracing/shading/LightSurface.h>
#include <raytracing/shading/BoxLightFaces.h>
#include <raytracing/shading/shaders/EnvironmentShader.h>
#include <raytracing/shading/shaders/SkyShader.h>
#include <raytracing/shading/sky/air_depth.h>
#include <raytracing/shading/PhotometricProfile.h>
#include <raytracing/shading/Raytrace.h>
#include <raytracing/shading/SceneShaderContainment.h>
#include <raytracing/shading/SphereLightCap.h>
#include <raytracing/shading/weigh_facets_by_image.h>
#include <raytracing/shading/SpotLightPatch.h>
#include <raytracing/shading/SurfaceLightView.h>
#include <raytracing/shading/brdf/apply_brdf.h>
#include <raytracing/shading/brdf/SpecularFresnel.h>
#include <raytracing/shading/spectral/CumulativeSpectrum.h>
#include <raytracing/shading/spectral/wavelengths.h>

#include <algorithm>
#include <cmath>
#include <fstream>
#include <memory>
#include <numbers>
#include <string>
#include <vector>

namespace raytracer::test {
  TEST_CLASS(SceneShaderTest) {
    TEST_METHOD(ambientLightOfAColourSpectrumIsItsMeansTimesTheScale) {
      // the contexts take the scene's colour spectrum times the scale; without one, the RGB upsampled
      Scene scene{};
      const auto spectrum = std::make_shared<const spectral::CumulativeSpectrum>(spectral::CumulativeSpectrum::measured(
          static_cast<Float>(400), static_cast<Float>(100), floatArray({0.2, 0.6, 1.0, 0.4})
      ));
      const auto index = scene.addColorSpectrum(spectrum);
      const auto rgb = RGBS(Float4(static_cast<Float>(0.3), static_cast<Float>(0.5), static_cast<Float>(0.7), Zero<Float>()));
      constexpr auto Bandwidth = static_cast<Float>(6.25);
      scene.setAmbientLight(rgb, index, Two<Float>());
      const auto context = scene.createSpectralContext(static_cast<Float>(437), Bandwidth);
      const auto expected = spectrum->meanAt(context.wavelengths, Bandwidth) * Two<Float8>();
      for (auto lane = Zero<ASizeT>(); lane < Float8::SIZE; ++lane) {
        Assert::AreEqual(expected[lane], context.ambient.data[lane], static_cast<Float>(1e-6), L"the spectrum's",
                         LINE_INFO());
      }
      Assert::AreEqual(x(rgb.value), x(scene.getAmbientLight().value), L"its RGB kept", LINE_INFO());
      scene.setAmbientLight(rgb);
      const auto upsampled = scene.createSpectralContext(static_cast<Float>(437), Bandwidth);
      const auto fromRGB = upsampled.fromRGB(rgb.value);
      for (auto lane = Zero<ASizeT>(); lane < Float8::SIZE; ++lane) {
        Assert::AreEqual(fromRGB.data[lane], upsampled.ambient.data[lane], L"the RGB's", LINE_INFO());
      }
    }

    // A colour spectrum added as light (an emissive material's laser) counts in the contexts as a banded light of its
    // luminance does: the clamp's weights lowered in the line's lane, its line concentrated in a full render's stratum;
    // a reflectance doesn't count, nor a light's index once a reflectance replaces it
    TEST_METHOD(colourSpectraOfLightCountAsBandedLights) {
      Scene scene{};
      const auto laser = std::make_shared<const spectral::CumulativeSpectrum>(
          spectral::CumulativeSpectrum::narrowBand(static_cast<Float>(532), Zero<Float>()));
      const auto reflectance = std::make_shared<const spectral::CumulativeSpectrum>(
          spectral::CumulativeSpectrum::measured(
              static_cast<Float>(400), static_cast<Float>(100), floatArray({0.2, 0.6, 1.0, 0.4})));
      Assert::AreEqual(Zero<UInt_32>(), scene.addColorSpectrum(reflectance), L"a reflectance", LINE_INFO());
      Assert::AreEqual(One<UInt_32>(), scene.addColorSpectrum(laser, true), L"light", LINE_INFO());
      const auto& luminances = scene.getColorLightLuminances();
      Assert::AreEqual(Zero<Float>(), luminances[0], L"none for a reflectance", LINE_INFO());
      Assert::AreEqual(One<Float>(), luminances[1], static_cast<Float>(1e-4), L"the band's, 1", LINE_INFO());

      // a full render's stratum around 532 nm (lane 3: 532.5)
      const auto bandwidth = spectral::DELTA_LAMBDA / static_cast<Float>(9);
      const auto lit = scene.createSpectralContext(static_cast<Float>(382.5), bandwidth);
      const auto white = lit.fromRGB(One<RGBS>().value);
      const auto expected = white.data[3] * luminances[1] / laser->meanAt(lit.wavelengths, bandwidth)[3];
      Assert::AreEqual(expected, lit.clampWeights.data[3], expected * static_cast<Float>(1e-5), L"the line's lane",
                       LINE_INFO());
      Assert::IsTrue(expected < static_cast<Float>(0.1), L"far above white", LINE_INFO());
      Assert::AreEqual(One<Float>(), lit.clampWeights.data[0], L"elsewhere", LINE_INFO());
      Assert::IsTrue(lit.lineConcentration > static_cast<Float>(8), L"in one sub-sample", LINE_INFO());

      scene.setColorSpectrum(1, reflectance);
      Assert::AreEqual(Zero<Float>(), scene.getColorLightLuminances()[1], L"a reflectance in its place", LINE_INFO());
      const auto unlit = scene.createSpectralContext(static_cast<Float>(382.5), bandwidth);
      Assert::AreEqual(One<Float>(), unlit.clampWeights.data[3], L"no line", LINE_INFO());
      Assert::AreEqual(One<Float>(), unlit.lineConcentration, L"none concentrated", LINE_INFO());
      scene.clearColorSpectra();
      Assert::IsTrue(scene.getColorLightLuminances().empty(), L"cleared with the spectra", LINE_INFO());
    }

    // The specular lobe of an opaque surface of the F0 and weight 1
    static brdf::SpecularFresnel opaqueLobe(const Float F0) {
      return brdf::SpecularFresnel::opaque(One<spectral::SpectralVector>(), spectral::SpectralVector(F0));
    }

    // The compensation of the multiple scattering of the lobe of F0 1 seen at the cosine (Turquin 2019)
    static double multipleScattering(const Float cosine, const Float roughness) {
      return static_cast<double>(x1(opaqueLobe(One<Float>()).multipleScattering(cosine, roughness)));
    }

    // A point on the floor (y = -1) lit by a white light above it (y = 2, a point light or a sphere light of the
    // radius), with a sphere in between at the origin. Returns the diffuse lighting of the point, averaged over the
    // wavelengths; shadowRays gets the shadow rays it took.
    static Float diffuseBelowSphere(
        const Float4 &transmittance, const Float refractionIndex, const Float sphereRadius = Half<Float>(),
        const Float lightRadius = Zero<Float>(), const ASizeT areaLightRays = 16,
        const ASizeT areaLightFirstRays = 0, ASizeT *const shadowRays = nullptr
    ) {
      Scene scene{};
      auto sphere = std::make_unique<SceneObject>("sphere");
      sphere->setForm(std::make_unique<Sphere>());
      sphere->scale(Float3(sphereRadius, sphereRadius, sphereRadius));
      const auto none = Zero<Float4>();
      sphere->setDiffusionShader(std::make_unique<Resources::ConstMaterialShader>(none));
      // a specular lobe of weight 1: glass lets 1 - its Fresnel reflectance pass
      sphere->setReflectanceShader(std::make_unique<Resources::ConstMaterialShader>(zeroW(One<Float4>())));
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
      light->position = Float4(Zero<Float>(), Two<Float>(), Zero<Float>(), One<Float>());
      light->emittance = One<RGBS>();
      light->radius = lightRadius;
      scene.getLights().push_back(std::move(light));

      const auto context = scene.createSpectralContext(spectral::LAMBDA_MIN + Half<Float>() * spectral::LAMBDA_RANGE);
      SceneIntersection floor{};
      floor.vertex = Float4(Zero<Float>(), NegativeOne<Float>(), Zero<Float>(), One<Float>());
      floor.surfaceNormal = OneY<Float4>();
      floor.smoothedNormal = floor.surfaceNormal;
      const Raytrace incident{
          RayCast{
              Ray{Float4(Zero<Float>(), Zero<Float>(), NegativeTwo<Float>(), One<Float>()),
                  normalize3(Float4(Zero<Float>(), NegativeOne<Float>(), Two<Float>(), Zero<Float>()))},
              Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(100)
          },
          nullptr, 0, One<Float>(), &context
      };
      PerLightShadowCache::ShadowCacheType shadowCache(1);
      StatisticsCookie statistics{};

      const auto lighting = scene.sampleLighting(
          incident, Float4(static_cast<Float>(1e-6)), Half<Float>(), brdf::SpecularFresnel(), floor, areaLightRays,
          0, 0, shadowCache, statistics, 0, areaLightFirstRays
      );
      if (shadowRays) {
        *shadowRays = statistics.shadowRays;
      }
      return horizontalSum(lighting.diffuse.data) / static_cast<Float>(8);
    }

    // A white light 3 above a floor point, dimmed to 1/16 at the point, as SceneShader::sample lights the point
    // for a ray of the visibility index and the importance, with the cutoff 1/512. Returns the diffuse lighting.
    static Float dimLightFor(const Float visibilityIndex, const Float importance) {
      Scene scene{};
      auto aside = std::make_unique<SceneObject>("sphere aside");
      aside->setForm(std::make_unique<Sphere>());
      aside->translate(Float3(static_cast<Float>(5), Zero<Float>(), Zero<Float>()));
      scene.getSceneObjects().push_back(std::move(aside));
      scene.buildSceneGraph();

      auto light = std::make_unique<LightInfo>();
      light->position = Float4(Zero<Float>(), Two<Float>(), Zero<Float>(), One<Float>());
      // an intensity of 9/16 at the distance 3: the irradiance 1/16
      light->emittance = static_cast<Float>(0.5625) * One<RGBS>();
      scene.getLights().push_back(std::move(light));

      const auto context = scene.createSpectralContext(spectral::LAMBDA_MIN + Half<Float>() * spectral::LAMBDA_RANGE);
      SceneIntersection floor{};
      floor.vertex = Float4(Zero<Float>(), NegativeOne<Float>(), Zero<Float>(), One<Float>());
      floor.surfaceNormal = OneY<Float4>();
      floor.smoothedNormal = floor.surfaceNormal;
      PerLightShadowCache::ShadowCacheType shadowCache(1);
      StatisticsCookie statistics{};
      SceneShaderContainment containment{shadowCache, statistics};
      containment.incidentRay = Raytrace{
          RayCast{
              Ray{Float4(Zero<Float>(), Zero<Float>(), NegativeTwo<Float>(), One<Float>()),
                  normalize3(Float4(Zero<Float>(), NegativeOne<Float>(), Two<Float>(), Zero<Float>()))},
              Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(100)
          },
          nullptr, 1, visibilityIndex, &context
      };
      containment.incidentRay.importance = importance;
      containment.roughness = Half<Float>();
      containment.visibilityCutoff = static_cast<Float>(1.0 / 512.0);

      const auto lighting = scene.sample(containment, floor);
      return horizontalSum(lighting.diffuse.data) / static_cast<Float>(8);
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
      object->setReflectanceShader(std::make_unique<Resources::ConstMaterialShader>(zeroW(One<Float4>())));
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
      return occluder(std::make_unique<Sphere>(), Float3(radius, radius, radius), Zero<Float3>());
    }

    // A sphere far off to the side, which hides nothing
    static std::unique_ptr<SceneObject> nothing() {
      return occluder(
          std::make_unique<Sphere>(), One<Float3>(), Float3(static_cast<Float>(50), Zero<Float>(), Zero<Float>())
      );
    }

    // A white square light of radiance 1 and the half size at the height, emitting downwards
    static std::unique_ptr<LightInfo> squareLight(const Float halfSize, const Float height) {
      auto light = std::make_unique<LightInfo>();
      light->position = Float4(Zero<Float>(), height, Zero<Float>(), One<Float>());
      light->emittance = One<RGBS>();
      light->halfExtents = Float4(halfSize, Zero<Float>(), halfSize, Zero<Float>());
      light->emittingFaces = LightInfo::faceBit(1, false);
      return light;
    }

    struct FloorLighting {
      Float diffuse;
      Float specular;
    };

    // The lighting of a point on the floor (y = -1, seen from (0, 0, -2)) by the light, with the object in the scene
    // and up to the samples shadow rays: diffuse and specular, averaged over the wavelengths and divided by the
    // average of upsampled white. With a lobe, the highlights are that lobe's (around the floor's normal +y, for
    // the view direction floorView()). firstRays is the area lights' first rays (areaLightFirstRays); shadowRays gets
    // the shadow rays taken; the seed picks their sample pattern.
    static FloorLighting floorLighting(
        std::unique_ptr<SceneObject> object, std::unique_ptr<LightInfo> light, const ASizeT samples = 16,
        const Float roughness = Half<Float>(), const Float F0 = Zero<Float>(), const ASizeT glossyRays = 0,
        const bool fromBelow = false, const Lobe *const lobe = nullptr, const ASizeT firstRays = 0,
        ASizeT *const shadowRays = nullptr, const UInt_32 seed = 0
    ) {
      Scene scene{};
      scene.getSceneObjects().push_back(std::move(object));
      scene.buildSceneGraph();
      scene.getLights().push_back(std::move(light));

      const auto context = scene.createSpectralContext(spectral::LAMBDA_MIN + Half<Float>() * spectral::LAMBDA_RANGE);
      SceneIntersection floor{};
      floor.vertex = Float4(Zero<Float>(), NegativeOne<Float>(), Zero<Float>(), One<Float>());
      floor.surfaceNormal = OneY<Float4>();
      floor.smoothedNormal = floor.surfaceNormal;
      const auto direction = normalize3(
          Float4(Zero<Float>(), fromBelow ? One<Float>() : NegativeOne<Float>(), Two<Float>(), Zero<Float>())
      );
      floor.reflectedDirection = Float4(Zero<Float>(), -y(direction), z(direction), Zero<Float>());
      floor.smoothedNdotI = Float4(dot3(floor.smoothedNormal, direction));
      Raytrace incident{
          RayCast{
              Ray{Float4(
                      Zero<Float>(), fromBelow ? NegativeTwo<Float>() : Zero<Float>(), NegativeTwo<Float>(),
                      One<Float>()
                  ),
                  direction},
              Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(100)
          },
          nullptr, 0, One<Float>(), &context
      };
      incident.strataSeed = seed;
      PerLightShadowCache::ShadowCacheType shadowCache(1);
      StatisticsCookie statistics{};

      const auto lighting =
          lobe ? scene.sampleLighting(
                     incident, Float4(static_cast<Float>(1e-6)), *lobe, roughness, opaqueLobe(F0), floor, samples,
                     glossyRays, 0, shadowCache, statistics, 0, firstRays
                 )
               : scene.sampleLighting(
                     incident, Float4(static_cast<Float>(1e-6)), roughness, opaqueLobe(F0), floor, samples, glossyRays,
                     0, shadowCache, statistics, 0, firstRays
                 );
      if (shadowRays) {
        *shadowRays = statistics.shadowRays;
      }
      const auto white = horizontalSum(context.fromRGB(zeroW(One<Float4>())).data);
      return {horizontalSum(lighting.diffuse.data) / white, horizontalSum(lighting.specular.data) / white};
    }

    // The diffuse lighting of the floor's points at the xs (z = 0, one after the other with one shadow cache) by a
    // white point light at (0, 2, 0) through the objects, averaged over the wavelengths
    static std::vector<Float> lightingThrough(
        std::vector<std::unique_ptr<SceneObject>> objects, const std::vector<double> &xs = {0.0}
    ) {
      Scene scene{};
      scene.getSceneObjects() = std::move(objects);
      scene.buildSceneGraph();
      scene.getLights().push_back(pointLightAt(Float4(Zero<Float>(), Two<Float>(), Zero<Float>(), One<Float>())));
      const auto context = scene.createSpectralContext(spectral::LAMBDA_MIN + Half<Float>() * spectral::LAMBDA_RANGE);
      PerLightShadowCache::ShadowCacheType shadowCache(1);
      StatisticsCookie statistics{};
      std::vector<Float> lightings;
      for (const auto column : xs) {
        auto floor = floorPoint();
        floor.vertex = Float4(static_cast<Float>(column), NegativeOne<Float>(), Zero<Float>(), One<Float>());
        const Raytrace incident{
            RayCast{
                Ray{Float4(static_cast<Float>(column), Zero<Float>(), NegativeTwo<Float>(), One<Float>()),
                    normalize3(Float4(Zero<Float>(), NegativeOne<Float>(), Two<Float>(), Zero<Float>()))},
                Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(100)
            },
            nullptr, 0, One<Float>(), &context
        };
        const auto lighting = scene.sampleLighting(
            incident, Float4(static_cast<Float>(1e-6)), Half<Float>(), brdf::SpecularFresnel(), floor, 16, 0, 0,
            shadowCache, statistics
        );
        lightings.push_back(horizontalSum(lighting.diffuse.data) / static_cast<Float>(8));
      }
      return lightings;
    }

    // A clear pane or solid: nothing absorbed
    static std::unique_ptr<SceneObject> clearGlass(
        std::unique_ptr<const Form> form, const Float3 &scale, const Float3 &translation,
        const Float refractionIndex = RefractionIndices::Glass
    ) {
      return occluder(
          std::move(form), scale, translation, zeroW(Float4(static_cast<Float>(1e6))), refractionIndex
      );
    }

    // The direction towards the viewer of floorLighting's point
    static Float4 floorView() {
      return -normalize3(Float4(Zero<Float>(), NegativeOne<Float>(), Two<Float>(), Zero<Float>()));
    }

    // A white point light of intensity 1 at the position
    static std::unique_ptr<LightInfo> pointLightAt(const Float4 &position) {
      auto light = std::make_unique<LightInfo>();
      light->position = position;
      light->emittance = One<RGBS>();
      return light;
    }

    // The floor point of floorLighting, seen from (0, 0, -2)
    static SceneIntersection floorPoint() {
      SceneIntersection floor{};
      floor.vertex = Float4(Zero<Float>(), NegativeOne<Float>(), Zero<Float>(), One<Float>());
      floor.surfaceNormal = OneY<Float4>();
      floor.smoothedNormal = floor.surfaceNormal;
      floor.smoothedNdotI = Float4(dot3(
          floor.smoothedNormal, normalize3(Float4(Zero<Float>(), NegativeOne<Float>(), Two<Float>(), Zero<Float>()))
      ));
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
        const Float cutoff = static_cast<Float>(1e-6)
    ) {
      Scene scene{};
      scene.getSceneObjects().push_back(nothing());
      scene.buildSceneGraph();
      scene.getLights().push_back(std::make_unique<LightInfo>(light));
      const auto context = scene.createSpectralContext(spectral::LAMBDA_MIN + Half<Float>() * spectral::LAMBDA_RANGE);
      const Raytrace incident{
          RayCast{
              Ray{Float4(Zero<Float>(), Zero<Float>(), NegativeTwo<Float>(), One<Float>()),
                  normalize3(intersection.vertex - Float4(0, 0, -2, 1))},
              Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(100)
          },
          nullptr, 0, One<Float>(), &context
      };
      const auto density =
          scene.lightPointDensity(*scene.getLights().front(), incident, Float4(cutoff), intersection, toPoint);
      const auto white = horizontalSum(context.fromRGB(zeroW(One<Float4>())).data);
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
      const auto V = -normalize3(Float4(Zero<Float>(), NegativeOne<Float>(), Two<Float>(), Zero<Float>()));
      const auto NoV = dot3(N, V);
      Scene scene{};
      scene.getSceneObjects().push_back(nothing());
      scene.buildSceneGraph();
      scene.getLights().push_back(std::make_unique<LightInfo>(light));
      const auto context = scene.createSpectralContext(spectral::LAMBDA_MIN + Half<Float>() * spectral::LAMBDA_RANGE);
      const Raytrace incident{
          RayCast{
              Ray{Float4(Zero<Float>(), Zero<Float>(), NegativeTwo<Float>(), One<Float>()), -V},
              Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(100)
          },
          nullptr, 0, One<Float>(), &context
      };
      const auto white = horizontalSum(context.fromRGB(zeroW(One<Float4>())).data);
      constexpr ASizeT Samples = 1 << 16;
      auto sum = 0.0;
      for (ASizeT i = 0; i < Samples; ++i) {
        const auto L = brdf::sampleGGX(N, V, sequencePoint2D(7u, i), roughness);
        const auto NoL = dot3(N, L);
        const auto distance = distanceTo(L);
        if (!(NoL > Zero<Float>()) || distance < Zero<Float>()) {
          continue;
        }
        const auto density = scene.lightPointDensity(
            *scene.getLights().front(), incident, Float4(static_cast<Float>(1e-6)), floor, L * distance
        );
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

    // A profile whose intensity falls evenly from 1 along its axis to 0.5 at 90 degrees from it, the same all around
    static std::shared_ptr<const PhotometricProfile> fallingProfile() {
      return std::make_shared<const PhotometricProfile>(
          *PhotometricProfile::parse("TILT=NONE\n1 1000 1 3 1 1 2 0 0 0\n1 1 100\n0 45 90\n0\n10 7.5 5\n")
      );
    }

    // The radiance of fallingProfile's opening of peak radiance 1 towards a direction at the cosine to its axis: the
    // intensity over the cosine, which is at least PhotometricProfile::MinOpeningCosine; none behind it
    static double fallingRadiance(const double cosine) {
      if (!(cosine > 0.0)) {
        return 0.0;
      }
      const auto share = 1.0 - std::acos(std::min(cosine, 1.0)) / std::numbers::pi;
      return share / std::max(cosine, 0.1);
    }

    // A photometric light with a size: the profile's light from a rectangle or an ellipse across the axis, halfU each
    // way along its first tangent (z x axis) and halfV along the second, of radiance 1 along the profile's peak
    static std::unique_ptr<LightInfo> sizedPhotometricLight(
        const std::shared_ptr<const PhotometricProfile> &profile, const Float4 &position, const Float4 &axis,
        const ShapeLightKind kind, const Float halfU, const Float halfV
    ) {
      auto light = std::make_unique<LightInfo>();
      light->position = position;
      light->emittance = One<RGBS>();
      PhotometricLightGeometry geometry{};
      geometry.profile = profile;
      geometry.axis = axis;
      geometry.tangentU = normalize3(cross3(OneZ<Float4>(), axis));
      geometry.tangentV = cross3(axis, geometry.tangentU);
      light->photometric = geometry;
      ShapeLightGeometry shape{};
      shape.kind = kind;
      shape.axis = axis;
      shape.tangentU = geometry.tangentU;
      shape.tangentV = geometry.tangentV;
      shape.radius = halfU;
      shape.halfLength = halfV;
      shape.twoSided = profile->lightsBehind();
      light->shape = shape;
      return light;
    }

    // The irradiance of fallingProfile's rectangle at floorLighting's point, without shadows: the integral of its
    // radiance towards the point over its area, in cells
    static double fallingRectangleIrradiance(const LightInfo &light) {
      const auto &shape = *light.shape;
      const auto toCenter = light.position - floorPoint().vertex;
      constexpr int Cells = 400;
      auto sum = 0.0;
      for (auto i = 0; i < Cells; ++i) {
        for (auto j = 0; j < Cells; ++j) {
          const auto u = shape.radius * (Two<Float>() * (static_cast<Float>(i) + Half<Float>()) / Cells - One<Float>());
          const auto v =
              shape.halfLength * (Two<Float>() * (static_cast<Float>(j) + Half<Float>()) / Cells - One<Float>());
          const auto toPoint = toCenter + shape.tangentU * u + shape.tangentV * v;
          const auto distanceSquared = static_cast<double>(dot3(toPoint, toPoint));
          const auto distance = std::sqrt(distanceSquared);
          const auto cosine = -static_cast<double>(dot3(toPoint, shape.axis)) / distance;
          const auto floorCosine = static_cast<double>(y(toPoint)) / distance;
          if (floorCosine > 0.0) {
            sum += fallingRadiance(cosine) * cosine * floorCosine / distanceSquared;
          }
        }
      }
      return sum * 4.0 * static_cast<double>(shape.radius * shape.halfLength) / (static_cast<double>(Cells) * Cells);
    }

    // Where a ray from floorLighting's point in the unit direction meets the light's flat shape, -1 where it misses
    static Float distanceToShape(const LightInfo &light, const Float4 &L) {
      const auto &shape = *light.shape;
      const auto toCenter = light.position - floorPoint().vertex;
      const auto distance = dot3(toCenter, shape.axis) / dot3(L, shape.axis);
      if (!(distance > Zero<Float>())) {
        return NegativeOne<Float>();
      }
      return shape.glowsAt(L * distance - toCenter, L, static_cast<Float>(1e-4)) ? distance : NegativeOne<Float>();
    }

    // A sphere light of radiance 1 (the intensity pi r^2 with quadratic falloff) and the radius, the distance along the
    // floor point's reflection (0, 1, 2) / sqrt(5)
    static std::unique_ptr<LightInfo> sphereLightInReflection(const Float radius, const Float distance) {
      auto light = std::make_unique<LightInfo>();
      light->position = Float4(Zero<Float>(), NegativeOne<Float>(), Zero<Float>(), One<Float>())
                        + normalize3(Float4(Zero<Float>(), One<Float>(), Two<Float>(), Zero<Float>())) * distance;
      light->emittance = RGBS(zeroW(Float4(Pi<Float>() * radius * radius)));
      light->radius = radius;
      return light;
    }

    // The distance from the floor point along L to the sphere light's near side, negative for a miss
    static Float distanceToSphere(const LightInfo &light, const Float4 &L) {
      const auto toCenter = light.position - Float4(Zero<Float>(), NegativeOne<Float>(), Zero<Float>(), One<Float>());
      const auto along = dot3(toCenter, L);
      const auto squared = sqr(light.radius) - (dot3(toCenter, toCenter) - sqr(along));
      return squared >= Zero<Float>() ? along - std::sqrt(squared) : NegativeOne<Float>();
    }

    // The integral of the GGX BRDF (F = 1) times the cosine over the sphere light's solid angle, seen from the floor
    // point, in polar coordinates around the direction to its center
    static double sphereLightHighlightReference(const LightInfo &light, const Float roughness) {
      const auto floor = floorPoint();
      const auto V = -normalize3(Float4(Zero<Float>(), NegativeOne<Float>(), Two<Float>(), Zero<Float>()));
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
          if (NoL <= Zero<Float>()) {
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
        const Float height, const Float emitterRadius = static_cast<Float>(0.2),
        const Float honeycombSlope = Zero<Float>()
    ) {
      auto light = std::make_unique<LightInfo>();
      light->position = Float4(Zero<Float>(), height, Zero<Float>(), One<Float>());
      light->emittance = One<RGBS>();
      SpotLightGeometry spot{};
      spot.emitterHalfSize = Float4(emitterRadius, emitterRadius, Zero<Float>(), Zero<Float>());
      spot.shutterHalfSize = Float4(static_cast<Float>(0.3), static_cast<Float>(0.3), Zero<Float>(), Zero<Float>());
      spot.length = Half<Float>();
      spot.honeycombSlope = honeycombSlope;
      light->spot = spot;
      return light;
    }

    // A white spot light of radiance 1 with its shutter the distance along floorLighting's reflection (by default at
    // (0, 2, 6)), aimed back at the floor point: an emitter disc of the radius the length behind a disc shutter
    static std::unique_ptr<LightInfo> spotLightInReflection(
        const Float distance = std::sqrt(static_cast<Float>(45)), const Float emitterRadius = static_cast<Float>(0.2),
        const Float shutterRadius = static_cast<Float>(0.3), const Float length = Half<Float>()
    ) {
      const auto reflection = normalize3(Float4(Zero<Float>(), One<Float>(), Two<Float>(), Zero<Float>()));
      auto light = spotLight(Two<Float>(), emitterRadius);
      light->position = floorPoint().vertex + reflection * distance;
      auto &spot = *light->spot;
      spot.shutterHalfSize = Float4(shutterRadius, shutterRadius, Zero<Float>(), Zero<Float>());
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
      if (!(distance > Zero<Float>())) {
        return NegativeOne<Float>();
      }
      return spot.withinShutter(spot.frameCoordinates(L * distance - toShutter), Zero<Float>()) ? distance
                                                                                                : NegativeOne<Float>();
    }

    // The highlight of the spot light (radiance 1, F = 1) at floorLighting's point: the GGX BRDF integrated over the
    // part of its emitter seen through the shutter, from many points spread evenly over it
    static double spotLightHighlightReference(const LightInfo &light, const Float roughness) {
      const auto floor = floorPoint();
      const SpotLightPatch patch(light, floor.vertex, floor.smoothedNormal);
      const auto V = -normalize3(Float4(Zero<Float>(), NegativeOne<Float>(), Two<Float>(), Zero<Float>()));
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
      return SpotLightPatch(
                 light, Float4(Zero<Float>(), NegativeOne<Float>(), Zero<Float>(), One<Float>()), Float4(0, 1, 0, 0)
      )
          .projectedSolidAngle;
    }

    // The irradiance per radiance of the square light at the floor point, without shadows
    static Float squareLightIrradiance(const Float halfSize, const Float height) {
      return BoxLightFaces(
                 *squareLight(halfSize, height),
                 Float4(Zero<Float>(), NegativeOne<Float>(), Zero<Float>(), One<Float>()), Float4(0, 1, 0, 0)
      )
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
      return environmentFloorLighting(samples, diffuseRays, Half<Float>(), Zero<Float>()).diffuse;
    }

    // The same with the highlight of a surface of the roughness and F0, or of the latitude-longitude sky (nullptr: the
    // white one) with the object in the scene
    static FloorLighting environmentFloorLighting(
        const ASizeT samples, const ASizeT diffuseRays, const Float roughness, const Float F0,
        std::unique_ptr<SceneObject> object = nothing(), const HDRImage *const sky = nullptr
    ) {
      HDRImage image(Size2(8, 4));
      for (ASizeT index = 0; index < 32; ++index) {
        image[index] = zeroW(One<Float4>());
      }
      Scene scene{};
      scene.getSceneObjects().push_back(std::move(object));
      scene.buildSceneGraph();
      scene.setBackgroundShader(
          std::make_unique<EnvironmentShader>(sky ? *sky : image, EnvironmentProjection::LatitudeLongitude)
      );
      const auto context = scene.createSpectralContext(spectral::LAMBDA_MIN + Half<Float>() * spectral::LAMBDA_RANGE);
      const auto floor = floorPoint();
      const Raytrace incident{
          RayCast{
              Ray{Float4(Zero<Float>(), Zero<Float>(), NegativeTwo<Float>(), One<Float>()),
                  normalize3(Float4(Zero<Float>(), NegativeOne<Float>(), Two<Float>(), Zero<Float>()))},
              Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(100)
          },
          nullptr, 0, One<Float>(), &context
      };
      PerLightShadowCache::ShadowCacheType shadowCache(1);
      StatisticsCookie statistics{};
      const auto lighting = scene.sampleLighting(
          incident, Float4(static_cast<Float>(1e-6)), roughness, opaqueLobe(F0), floor, samples, 0, 0, shadowCache,
          statistics, diffuseRays
      );
      const auto white = horizontalSum(context.fromRGB(zeroW(One<Float4>())).data);
      return {horizontalSum(lighting.diffuse.data) / white, horizontalSum(lighting.specular.data) / white};
    }

    TEST_METHOD(anEnvironmentsHighlightKeepsAWhiteFurnacesLight) {
      // a lobe that reflects all (F0 = 1) under radiance 1 from all directions reflects 1: the shadow rays' highlight
      // integrates the lobe, the compensation of its multiple scattering with it
      for (const auto roughness : floatArray({0.3, 0.6})) {
        const auto lit = environmentFloorLighting(4096, 0, roughness, One<Float>());
        Assert::AreEqual(One<Float>(), lit.specular, static_cast<Float>(0.03), L"all of the light", LINE_INFO());
      }
      // no lobe, no highlight
      Assert::AreEqual(
          Zero<Float>(), environmentFloorLighting(64, 0, Half<Float>(), Zero<Float>()).specular, L"no lobe", LINE_INFO()
      );
    }

    TEST_METHOD(anEnvironmentLightsAsALight) {
      // alone, its shadow rays bring all of its irradiance, pi; weighed against as many diffuse rays, their share of
      // it: the integral of the cosine times the weight over the hemisphere (its density 1 / (4 pi), theirs cos / pi)
      constexpr ASizeT Samples = 2048;
      const auto alone = environmentLighting(Samples, 0);
      Assert::AreEqual(
          std::numbers::pi_v<Float>, alone, static_cast<Float>(0.02) * std::numbers::pi_v<Float>, L"alone", LINE_INFO()
      );
      auto share = 0.0;
      constexpr int Steps = 2000;
      for (int step = 0; step < Steps; ++step) {
        const auto theta = (step + 0.5) * 0.5 * std::numbers::pi / Steps;
        const auto cosine = std::cos(theta);
        const auto weight = SceneShader::environmentWeight(
            Samples, One<Float>() / (static_cast<Float>(4) * std::numbers::pi_v<Float>), Samples,
            static_cast<Float>(cosine / std::numbers::pi)
        );
        share += 2.0 * std::numbers::pi * std::sin(theta) * cosine * weight * 0.5 * std::numbers::pi / Steps;
      }
      const auto weighed = environmentLighting(Samples, Samples);
      Assert::IsTrue(weighed < static_cast<Float>(0.9) * alone, L"the diffuse rays take a share", LINE_INFO());
      Assert::AreEqual(share, static_cast<double>(weighed), 0.02 * share, L"the shadow rays' share", LINE_INFO());
      Assert::AreEqual(
          Zero<Float>(), environmentLighting(0, Samples), Zero<Float>(), L"without shadow rays", LINE_INFO()
      );
    }

    // A latitude-longitude sky of the width (half as high), black but for a sun of the angular radius straight above,
    // whose radiance lights a surface facing it to 1: each row the share of its solid angle that the disc covers
    static std::unique_ptr<HDRImage> sunSky(const ASizeT width, const double angularRadius) {
      const auto height = width / 2;
      auto sky = std::make_unique<HDRImage>(Size2(width, height));
      const auto radiance = 1.0 / (std::numbers::pi * std::sin(angularRadius) * std::sin(angularRadius));
      for (ASizeT row = 0; row < height; ++row) {
        // row 0 at the bottom: the polar angles of the row's edges, the upper one first
        const auto upper = std::numbers::pi * (1.0 - static_cast<double>(row + 1) / static_cast<double>(height));
        const auto lower = std::numbers::pi * (1.0 - static_cast<double>(row) / static_cast<double>(height));
        const auto edge = std::min(std::max(angularRadius, upper), lower);
        const auto share = (std::cos(upper) - std::cos(edge)) / (std::cos(upper) - std::cos(lower));
        for (ASizeT column = 0; column < width; ++column) {
          (*sky)[row * width + column] = zeroW(Float4(static_cast<Float>(radiance * share)));
        }
      }
      return sky;
    }

    TEST_METHOD(aSunInTheEnvironmentLightsAsADirectionalLightOfItsSize) {
      // a sun of the angular radius 0.1 straight above in a black sky and a directional light of its size and
      // irradiance: the same light on the floor point, and the same penumbra beside the sphere of
      // directionalLightCastsSoftShadowsOfItsAngularSize
      constexpr ASizeT Samples = 256;
      const auto angularRadius = static_cast<Float>(0.1);
      const auto sky = sunSky(1024, static_cast<double>(angularRadius));
      const auto sphere = [] {
        return occluder(
            std::make_unique<Sphere>(), Half<Float3>(), Float3(static_cast<Float>(0.52), Zero<Float>(), Zero<Float>())
        );
      };
      const auto sun = [&sky](std::unique_ptr<SceneObject> object) {
        return environmentFloorLighting(Samples, 0, Half<Float>(), Zero<Float>(), std::move(object), sky.get())
            .diffuse;
      };
      const auto directional = [angularRadius](std::unique_ptr<SceneObject> object) {
        auto light = std::make_unique<LightInfo>();
        light->direction = OneY<Float4>();
        light->setAngularRadius(angularRadius);
        light->emittance = One<RGBS>();
        return floorLighting(std::move(object), std::move(light), Samples).diffuse;
      };
      const auto open = sun(nothing());
      const auto directionalOpen = directional(nothing());
      Assert::AreEqual(directionalOpen, open, static_cast<Float>(0.02) * directionalOpen, L"the same light", LINE_INFO());
      Assert::AreEqual(
          One<Float>(),
          EnvironmentShader(*sky, EnvironmentProjection::LatitudeLongitude).irradiance(OneY<Float4>()),
          static_cast<Float>(0.02), L"the irradiance the explorer shows", LINE_INFO()
      );
      const auto penumbra = sun(sphere()) / open;
      const auto directionalPenumbra = directional(sphere()) / directionalOpen;
      Assert::IsTrue(
          directionalPenumbra > static_cast<Float>(0.2) && directionalPenumbra < static_cast<Float>(0.8), L"a penumbra",
          LINE_INFO()
      );
      Assert::AreEqual(directionalPenumbra, penumbra, static_cast<Float>(0.05), L"the same penumbra", LINE_INFO());
    }

    TEST_METHOD(aSmallSunInTheEnvironmentLightsWithoutNoise) {
      // a sun of one texel at 45 degrees of elevation in a dim sky: an open floor point takes its light, about 1, and
      // the sky's whatever the samples (the sun's cells apart, lit by their irradiance times the lit fraction). By
      // one distribution over all cells, 16 samples gave what those of them that met the sun's texel found there.
      constexpr ASizeT Width = 1024;
      const auto dim = static_cast<Float>(0.001);
      HDRImage sky(Size2(Width, Width / 2));
      for (ASizeT texel = 0; texel < Width * Width / 2; ++texel) {
        sky[texel] = zeroW(Float4(dim));
      }
      sky[384 * Width + 100] = zeroW(Float4(static_cast<Float>(53000)));
      const auto lit = [&sky](const ASizeT samples) {
        return environmentFloorLighting(samples, 0, Half<Float>(), Zero<Float>(), nothing(), &sky).diffuse;
      };
      const auto expected = EnvironmentShader(sky, EnvironmentProjection::LatitudeLongitude).irradiance(OneY<Float4>());
      Assert::AreEqual(One<Float>(), expected, static_cast<Float>(0.1), L"about 1", LINE_INFO());
      Assert::AreEqual(expected, lit(4096), static_cast<Float>(0.02) * expected, L"with many samples", LINE_INFO());
      for (const ASizeT samples : {2, 4, 16}) {
        Assert::AreEqual(expected, lit(samples), static_cast<Float>(0.02) * expected, L"with few", LINE_INFO());
      }
    }

    TEST_METHOD(aSmallSunStraightAboveLightsToo) {
      // the top row of a latitude-longitude map bright: a sun at the zenith, the radiance falling to the sky's from
      // half a row to a row and a half from it (0.53 degrees). Its light on the floor: 2 pi times the radiance times
      // 13 / 6 of that half row's angle squared, 1. The sampler has four small cells around the pole; as wedges of
      // the azimuth and the height their directions lay 2.5 degrees and more from it, and the floor took the sky's
      // light alone.
      constexpr ASizeT Width = 1024;
      const auto dim = static_cast<Float>(0.001);
      HDRImage sky(Size2(Width, Width / 2));
      for (ASizeT texel = 0; texel < Width * Width / 2; ++texel) {
        sky[texel] = zeroW(Float4(texel / Width == Width / 2 - 1 ? static_cast<Float>(7804) : dim));
      }
      const auto lit = [&sky](const ASizeT samples) {
        return environmentFloorLighting(samples, 0, Half<Float>(), Zero<Float>(), nothing(), &sky).diffuse;
      };
      const auto expected = One<Float>() + std::numbers::pi_v<Float> * dim;
      Assert::AreEqual(
          expected, EnvironmentShader(sky, EnvironmentProjection::LatitudeLongitude).irradiance(OneY<Float4>()),
          static_cast<Float>(0.05), L"the irradiance the explorer shows", LINE_INFO()
      );
      for (const ASizeT samples : {2, 16, 4096}) {
        Assert::AreEqual(expected, lit(samples), static_cast<Float>(0.05), L"its light", LINE_INFO());
      }
    }

    TEST_METHOD(photometricLightsLightAsPointLightsByTheirProfile) {
      // a profile whose intensity falls from 1 at the nadir to 0.5 at 90 degrees, rotationally symmetric; the light 2
      // above the floor point, aimed down, then turned 45 degrees
      const auto profile = std::make_shared<const PhotometricProfile>(*PhotometricProfile::parse(
          "TILT=NONE\n1 1000 1 3 1 1 2 0 0 0\n1 1 100\n0 45 90\n0\n10 7.5 5\n"
      ));
      const auto light = [&profile](const Float4 &aim) {
        auto photometric = std::make_unique<LightInfo>();
        photometric->position = Float4(Zero<Float>(), One<Float>(), Zero<Float>(), One<Float>());
        photometric->emittance = One<RGBS>();
        PhotometricLightGeometry geometry{};
        geometry.profile = profile;
        geometry.axis = aim;
        geometry.tangentU = normalize3(cross3(OneZ<Float4>(), aim));
        geometry.tangentV = cross3(aim, geometry.tangentU);
        photometric->photometric = geometry;
        return photometric;
      };
      auto point = std::make_unique<LightInfo>();
      point->position = Float4(Zero<Float>(), One<Float>(), Zero<Float>(), One<Float>());
      point->emittance = One<RGBS>();
      const auto pointLit = floorLighting(nothing(), std::move(point)).diffuse;
      Assert::AreEqual(
          pointLit, floorLighting(nothing(), light(-OneY<Float4>())).diffuse, static_cast<Float>(1e-4) * pointLit,
          L"its peak at the floor point", LINE_INFO()
      );
      Assert::AreEqual(
          static_cast<Float>(0.75) * pointLit,
          floorLighting(
              nothing(), light(normalize3(Float4(One<Float>(), NegativeOne<Float>(), Zero<Float>(), Zero<Float>())))
          )
              .diffuse,
          static_cast<Float>(1e-4) * pointLit, L"45 degrees off its nadir", LINE_INFO()
      );
    }

    TEST_METHOD(aSmallPhotometricOpeningLightsAsItsPointLight) {
      // an opening a five-hundredth of its distance across, of radiance 1: the point light of its area's intensity,
      // by the profile (photometricLightsLightAsPointLightsByTheirProfile), with and without samples (one a hundredth
      // across is 0.2 % darker under its peak, which its points see from 0.3 degrees beside it)
      const auto profile = fallingProfile();
      const auto position = Float4(Zero<Float>(), One<Float>(), Zero<Float>(), One<Float>());
      const auto pointLit = floorLighting(nothing(), pointLightAt(position)).diffuse;
      const auto tilted = normalize3(Float4(One<Float>(), NegativeOne<Float>(), Zero<Float>(), Zero<Float>()));
      const auto halfU = static_cast<Float>(0.004);
      const auto halfV = static_cast<Float>(0.002);
      for (const auto kind : {ShapeLightKind::Rectangle, ShapeLightKind::Ellipse}) {
        const auto area = (kind == ShapeLightKind::Rectangle ? static_cast<Float>(4) : Pi<Float>()) * halfU * halfV;
        for (const ASizeT samples : {ASizeT{16}, ASizeT{0}}) {
          const auto lit = [&](const Float4 &axis) {
            return floorLighting(
                       nothing(), sizedPhotometricLight(profile, position, axis, kind, halfU, halfV), samples
            )
                .diffuse;
          };
          Assert::AreEqual(
              area * pointLit, lit(-OneY<Float4>()), static_cast<Float>(1e-3) * area * pointLit,
              L"its peak at the floor point", LINE_INFO()
          );
          Assert::AreEqual(
              static_cast<Float>(0.75) * area * pointLit, lit(tilted), static_cast<Float>(1e-3) * area * pointLit,
              L"45 degrees off its axis", LINE_INFO()
          );
        }
      }
    }

    TEST_METHOD(aFlatPhotometricOpeningSeenEdgeOnLightsAsItsPointLight) {
      // the small opening 87 and 89.5 degrees off its axis: its radiance counts the cosine as at least 0.1, and its
      // middle sends the rest of the profile's intensity as a point
      const auto profile = fallingProfile();
      const auto position = Float4(Zero<Float>(), One<Float>(), Zero<Float>(), One<Float>());
      const auto pointLit = floorLighting(nothing(), pointLightAt(position)).diffuse;
      const auto halfU = static_cast<Float>(0.004);
      const auto halfV = static_cast<Float>(0.002);
      const auto area = static_cast<Float>(4) * halfU * halfV;
      const auto bright = static_cast<Float>(1000);
      for (const auto degrees : {87.0, 89.5}) {
        const auto angle = static_cast<Float>(degrees * std::numbers::pi / 180);
        const auto axis = Float4(std::sin(angle), -std::cos(angle), Zero<Float>(), Zero<Float>());
        const auto share = static_cast<Float>(1.0 - degrees / 180);
        for (const ASizeT samples : {ASizeT{16}, ASizeT{0}}) {
          // (bright enough for the cutoffs: edge-on it shows a twentieth of its area)
          auto light = sizedPhotometricLight(profile, position, axis, ShapeLightKind::Rectangle, halfU, halfV);
          light->emittance = One<RGBS>() * bright;
          const auto geometry = *light->photometric;
          Assert::AreEqual(
              share * static_cast<Float>(1 - std::cos(degrees * std::numbers::pi / 180) / 0.1),
              geometry.restFactor(-OneY<Float4>()), static_cast<Float>(1e-4), L"the rest", LINE_INFO()
          );
          const auto lit = floorLighting(nothing(), std::move(light), samples).diffuse;
          Assert::AreEqual(
              share * area * pointLit * bright, lit, static_cast<Float>(2e-3) * area * pointLit * bright,
              L"the profile's light",
              LINE_INFO()
          );
        }
      }
      // none within the limit, nor for a solid
      auto light = sizedPhotometricLight(profile, position, -OneY<Float4>(), ShapeLightKind::Rectangle, halfU, halfV);
      Assert::AreEqual(Zero<Float>(), light->photometric->restFactor(-OneY<Float4>()), L"along the axis", LINE_INFO());
      Assert::AreEqual(
          Zero<Float>(), light->photometric->restFactor(normalize3(Float4(One<Float>(), -static_cast<Float>(0.2),
                                                                         Zero<Float>(), Zero<Float>()))),
          L"78 degrees off", LINE_INFO()
      );
      // shadowed as a point light's
      const auto edgeOn = Float4(std::sin(static_cast<Float>(1.55)), -std::cos(static_cast<Float>(1.55)),
                                 Zero<Float>(), Zero<Float>());
      const auto shadowed = floorLighting(
          sphereOccluder(static_cast<Float>(0.25)),
          sizedPhotometricLight(profile, position, edgeOn, ShapeLightKind::Rectangle, halfU, halfV)
      ).diffuse;
      Assert::AreEqual(Zero<Float>(), shadowed, L"behind an occluder", LINE_INFO());
    }

    // A photometric light of radiance 1 whose opening is a solid of the half sizes along u, the axis and v
    static std::unique_ptr<LightInfo> solidPhotometricLight(
        const std::shared_ptr<const PhotometricProfile> &profile, const Float4 &position, const Float4 &axis,
        const PhotometricSolidKind kind, const Float4 &halfSizes
    ) {
      auto light = std::make_unique<LightInfo>();
      light->position = position;
      light->emittance = One<RGBS>();
      PhotometricLightGeometry geometry{};
      geometry.profile = profile;
      geometry.axis = axis;
      geometry.tangentU = normalize3(cross3(OneZ<Float4>(), axis));
      geometry.tangentV = cross3(axis, geometry.tangentU);
      geometry.solid = PhotometricSolid::of(kind, halfSizes);
      // the form's axes in the world: its y along the axis, a lying cylinder's along its length
      const auto u = geometry.tangentU * xxxx(halfSizes);
      const auto along = axis * yyyy(halfSizes);
      const auto v = geometry.tangentV * zzzz(halfSizes);
      std::shared_ptr<const Form> form;
      auto columns = MFloat4x4(u, along, v, OneW<Float4>());
      if (kind == PhotometricSolidKind::Box) {
        form = std::make_shared<RoundBox>(One<Float3>(), static_cast<Float>(0.01));
      } else if (kind == PhotometricSolidKind::Ellipsoid) {
        form = std::make_shared<Sphere>();
      } else {
        form = std::make_shared<CappedCone>(One<Float>(), One<Float>());
        if (kind == PhotometricSolidKind::CylinderAlongLength) {
          columns = MFloat4x4(along, u, v, OneW<Float4>());
        } else if (kind == PhotometricSolidKind::CylinderAlongWidth) {
          columns = MFloat4x4(u, v, along, OneW<Float4>());
        }
      }
      light->photometric = geometry;
      light->form = FormLightGeometry::of(form, transpose(columns));
      return light;
    }

    TEST_METHOD(aSmallPhotometricSolidLightsAsItsPointLight) {
      // a box, a cylinder, a spheroid and a lying cylinder a hundredth of their distance across, of radiance 1 along
      // the axis: the point light of the intensity of the area they show along it, by the profile, whatever area
      // they show towards the point
      const auto profile = fallingProfile();
      const auto position = Float4(Zero<Float>(), One<Float>(), Zero<Float>(), One<Float>());
      const auto pointLit = floorLighting(nothing(), pointLightAt(position)).diffuse;
      const auto tilted = normalize3(Float4(One<Float>(), NegativeOne<Float>(), Zero<Float>(), Zero<Float>()));
      const auto halfSizes =
          Float4(static_cast<Float>(0.004), static_cast<Float>(0.003), static_cast<Float>(0.002), Zero<Float>());
      for (const auto kind : {PhotometricSolidKind::Box, PhotometricSolidKind::Cylinder,
                              PhotometricSolidKind::Ellipsoid, PhotometricSolidKind::CylinderAlongLength,
                              PhotometricSolidKind::CylinderAlongWidth}) {
        const auto area = PhotometricSolid::of(kind, halfSizes).referenceArea;
        for (const ASizeT samples : {ASizeT{16}, ASizeT{0}}) {
          const auto lit = [&](const Float4 &axis) {
            const auto light = solidPhotometricLight(profile, position, axis, kind, halfSizes);
            Assert::IsTrue(light->form.has_value() && light->form->convex() != nullptr, L"a convex form",
                           LINE_INFO());
            return floorLighting(nothing(), solidPhotometricLight(profile, position, axis, kind, halfSizes), samples)
                .diffuse;
          };
          Assert::AreEqual(
              area * pointLit, lit(-OneY<Float4>()), static_cast<Float>(0.02) * area * pointLit,
              L"its peak at the floor point", LINE_INFO()
          );
          Assert::AreEqual(
              static_cast<Float>(0.75) * area * pointLit, lit(tilted), static_cast<Float>(0.02) * area * pointLit,
              L"45 degrees off its axis", LINE_INFO()
          );
        }
      }
    }

    TEST_METHOD(aPhotometricSolidShadowsAndGlowsByTheDirection) {
      // a box of 0.4 x 0.2 x 0.3 over the floor point: a sphere under it shadows it, and the glossy rays' density
      // takes the radiance towards the hit
      const auto position = Float4(Zero<Float>(), One<Float>(), Zero<Float>(), One<Float>());
      const auto halfSizes =
          Float4(static_cast<Float>(0.2), static_cast<Float>(0.1), static_cast<Float>(0.15), Zero<Float>());
      const auto light = [&] {
        return solidPhotometricLight(fallingProfile(), position, -OneY<Float4>(), PhotometricSolidKind::Box, halfSizes);
      };
      const auto open = floorLighting(nothing(), light(), 64).diffuse;
      Assert::IsTrue(open > Zero<Float>(), L"it lights", LINE_INFO());
      const auto shadowed = floorLighting(sphereOccluder(static_cast<Float>(0.25)), light(), 64).diffuse;
      Assert::IsTrue(shadowed < static_cast<Float>(0.99) * open, L"shadowed", LINE_INFO());
      // the bound holds the radiance of every direction
      const auto kept = light();
      const auto &geometry = *kept->photometric;
      for (auto step = 0; step < 64; ++step) {
        const auto angle = static_cast<Float>(step) * static_cast<Float>(0.1);
        const auto direction =
            normalize3(Float4(std::cos(angle), -std::cos(static_cast<Float>(0.37) * angle), std::sin(angle), Zero<Float>()));
        Assert::IsTrue(geometry.radianceFactor(direction) <= geometry.radianceBound() * static_cast<Float>(1.0001),
                       L"within its bound", LINE_INFO());
      }
      // straight down it is 1: the peak intensity per the area along the axis
      Assert::AreEqual(One<Float>(), geometry.radianceFactor(-OneY<Float4>()), static_cast<Float>(1e-4),
                       L"along the axis", LINE_INFO());
    }

    TEST_METHOD(aLambertianProfilesOpeningLightsAsADiscLight) {
      // the cosine as the profile (every degree): the same radiance towards every direction, a disc light's
      std::string angles;
      std::string cosines;
      for (auto degrees = 0; degrees <= 90; ++degrees) {
        angles += std::to_string(degrees) + " ";
        cosines += std::to_string(1000.0 * std::cos(degrees * std::numbers::pi / 180.0)) + " ";
      }
      const auto profile = std::make_shared<const PhotometricProfile>(*PhotometricProfile::parse(
          "TILT=NONE\n1 1000 1 91 1 1 2 0 0 0\n1 1 100\n" + angles + "\n0\n" + cosines + "\n"
      ));
      const auto position = Float4(static_cast<Float>(0.3), One<Float>(), Zero<Float>(), One<Float>());
      const auto radius = static_cast<Float>(0.4);
      const auto opening = [&] {
        return sizedPhotometricLight(profile, position, -OneY<Float4>(), ShapeLightKind::Ellipse, radius, radius);
      };
      const auto disc = [&] {
        auto light = opening();
        light->photometric.reset();
        light->shape->kind = ShapeLightKind::Disc;
        return light;
      };
      for (const ASizeT samples : {ASizeT{16}, ASizeT{0}}) {
        const auto expected = floorLighting(nothing(), disc(), samples).diffuse;
        Assert::AreEqual(
            expected, floorLighting(nothing(), opening(), samples).diffuse, static_cast<Float>(1e-3) * expected,
            L"unshadowed", LINE_INFO()
        );
      }
      const auto shadowed = floorLighting(sphereOccluder(static_cast<Float>(0.25)), disc()).diffuse;
      Assert::AreEqual(
          shadowed, floorLighting(sphereOccluder(static_cast<Float>(0.25)), opening()).diffuse,
          static_cast<Float>(2e-3) * shadowed, L"shadowed", LINE_INFO()
      );
      // the highlight on a rough floor too
      const auto highlight = floorLighting(nothing(), disc(), 64, static_cast<Float>(0.3), One<Float>()).specular;
      Assert::AreEqual(
          highlight, floorLighting(nothing(), opening(), 64, static_cast<Float>(0.3), One<Float>()).specular,
          static_cast<Float>(2e-3) * highlight, L"its highlight", LINE_INFO()
      );
    }

    TEST_METHOD(aPhotometricOpeningNearbyLightsAsTheIntegralOverIt) {
      // a rectangle 1 by 0.6, 1.1 from the floor point and turned from it: each of its points sends the profile's
      // radiance towards the point, which sees them under other angles than a point light's
      const auto light = [] {
        return sizedPhotometricLight(
            fallingProfile(), Float4(static_cast<Float>(0.3), Zero<Float>(), static_cast<Float>(0.2), One<Float>()),
            normalize3(Float4(static_cast<Float>(0.5), NegativeOne<Float>(), Zero<Float>(), Zero<Float>())),
            ShapeLightKind::Rectangle, Half<Float>(), static_cast<Float>(0.3)
        );
      };
      const auto reference = fallingRectangleIrradiance(*light());
      Assert::IsTrue(reference > 0.1, L"the reference sees it", LINE_INFO());
      const auto sampled = static_cast<double>(floorLighting(nothing(), light(), 1024).diffuse);
      Assert::AreEqual(reference, sampled, 0.01 * reference, L"with shadow rays", LINE_INFO());
      const auto few = static_cast<double>(floorLighting(nothing(), light(), 16).diffuse);
      Assert::AreEqual(reference, few, 0.05 * reference, L"with 16", LINE_INFO());
      // without samples by the direction of its middle: rough for a light this near
      const auto single = static_cast<double>(floorLighting(nothing(), light(), 0).diffuse);
      Assert::AreEqual(reference, single, 0.1 * reference, L"with one", LINE_INFO());
      // a point light of its intensity instead is far off
      const auto asPoint =
          static_cast<double>(floorLighting(nothing(), pointLightAt(light()->position)).diffuse) * 0.6;
      Assert::IsTrue(std::abs(asPoint - reference) > 0.1 * reference, L"not its point light's", LINE_INFO());
      const auto shadowed =
          static_cast<double>(floorLighting(sphereOccluder(static_cast<Float>(0.25)), light()).diffuse);
      Assert::IsTrue(shadowed < 0.99 * few, L"shadowed", LINE_INFO());
    }

    TEST_METHOD(aPhotometricOpeningLightsBehindWhereItsProfileDoes) {
      // a profile up to 180 degrees from its axis: the opening glows from both sides, a floor point behind it gets
      // the light of that side; one that ends at 90 degrees lights nothing there
      const auto around = std::make_shared<const PhotometricProfile>(
          *PhotometricProfile::parse("TILT=NONE\n1 1000 1 3 1 1 2 0 0 0\n1 1 100\n0 90 180\n0\n10 5 2\n")
      );
      const auto position = Float4(Zero<Float>(), One<Float>(), Zero<Float>(), One<Float>());
      const auto lit = [&](const std::shared_ptr<const PhotometricProfile> &profile, const ASizeT samples) {
        return floorLighting(
                   nothing(),
                   sizedPhotometricLight(
                       profile, position, OneY<Float4>(), ShapeLightKind::Ellipse, static_cast<Float>(0.02),
                       static_cast<Float>(0.02)
                   ),
                   samples
        )
            .diffuse;
      };
      const auto area = Pi<Float>() * static_cast<Float>(0.0004);
      const auto pointLit = floorLighting(nothing(), pointLightAt(position)).diffuse;
      for (const ASizeT samples : {ASizeT{16}, ASizeT{0}}) {
        Assert::AreEqual(
            static_cast<Float>(0.2) * area * pointLit, lit(around, samples),
            static_cast<Float>(2e-3) * area * pointLit, L"a fifth of the peak straight behind", LINE_INFO()
        );
        Assert::AreEqual(Zero<Float>(), lit(fallingProfile(), samples), L"nothing behind", LINE_INFO());
      }
    }

    TEST_METHOD(aPhotometricOpeningsHighlightIsTheIntegratedBRDF) {
      // a rectangle 3 along the floor point's reflection, turned from it: the shadow rays' highlight alone, and
      // weighed against 16 glossy rays plus their part, against the GGX BRDF times the profile's radiance integrated
      // over the directions that meet it
      const auto reflection = normalize3(Float4(Zero<Float>(), One<Float>(), Two<Float>(), Zero<Float>()));
      const auto V = Float4(Zero<Float>(), y(reflection), -z(reflection), Zero<Float>());
      const auto axis =
          normalize3(Float4(static_cast<Float>(0.4), NegativeOne<Float>(), NegativeTwo<Float>(), Zero<Float>()));
      const auto light = [&] {
        return sizedPhotometricLight(
            fallingProfile(), oneW(floorPoint().vertex + reflection * Float4(static_cast<Float>(3))), axis,
            ShapeLightKind::Rectangle, Half<Float>(), static_cast<Float>(0.3)
        );
      };
      const auto lightInfo = light();
      const auto distanceTo = [&lightInfo](const Float4 &L) { return distanceToShape(*lightInfo, L); };
      constexpr ASizeT GlossyRays = 16;
      constexpr ASizeT ShadowRays = 1024;
      for (const auto roughness : floatArray({0.1, 0.3})) {
        constexpr int Steps = 500;
        const auto versine =
            One<Float>() - std::sqrt(One<Float>() - sqr(lightInfo->shape->boundingRadius() / static_cast<Float>(3)));
        const auto frame = tangentFrame(reflection);
        auto reference = 0.0;
        for (auto i = 0; i < Steps; ++i) {
          const auto cosine = One<Float>() - versine * (static_cast<Float>(i) + Half<Float>()) / Steps;
          const auto across = std::sqrt(One<Float>() - cosine * cosine);
          for (auto j = 0; j < Steps; ++j) {
            const auto turn = Two<Float>() * Pi<Float>() * (static_cast<Float>(j) + Half<Float>()) / Steps;
            const auto L = Float4(across * std::cos(turn), across * std::sin(turn), cosine, Zero<Float>()) * frame;
            if (y(L) > Zero<Float>() && distanceTo(L) > Zero<Float>()) {
              reference += static_cast<double>(brdf::evaluateGGX_DG(y(V), y(L), y(normalize3(V + L)), roughness) * y(L))
                           * fallingRadiance(-static_cast<double>(dot3(L, axis)));
            }
          }
        }
        const auto compensation = multipleScattering(y(V), roughness);
        reference *= 2.0 * std::numbers::pi * versine / (static_cast<double>(Steps) * Steps) * compensation;

        const auto alone = floorLighting(nothing(), light(), ShadowRays, roughness, One<Float>()).specular;
        const auto shadowPart =
            floorLighting(nothing(), light(), ShadowRays, roughness, One<Float>(), GlossyRays).specular;
        const auto glossy = glossyPart(*lightInfo, roughness, GlossyRays, ShadowRays, distanceTo);
        Assert::AreEqual(reference, static_cast<double>(alone), 0.03 * reference, L"shadow rays alone", LINE_INFO());
        Assert::IsTrue(shadowPart < alone, L"the glossy rays take a part", LINE_INFO());
        Assert::AreEqual(reference, shadowPart + glossy * compensation, 0.03 * reference, L"both parts", LINE_INFO());
        // a rough approximation without samples
        const auto representative = floorLighting(nothing(), light(), 0, roughness, One<Float>()).specular;
        Assert::IsTrue(
            representative > 0.25 * reference && representative < 2.5 * reference, L"without samples", LINE_INFO()
        );
      }
    }

    TEST_METHOD(lightPointDensityOfAPhotometricOpeningTakesItsRadianceTowardsTheHit) {
      // the glossy rays' side of the highlight: the opening's points by the profile's radiance towards the hit
      const auto reflection = normalize3(Float4(Zero<Float>(), One<Float>(), Two<Float>(), Zero<Float>()));
      const auto axis =
          normalize3(Float4(static_cast<Float>(0.4), NegativeOne<Float>(), NegativeTwo<Float>(), Zero<Float>()));
      const auto floor = floorPoint();
      const auto light = sizedPhotometricLight(
          fallingProfile(), oneW(floor.vertex + reflection * Float4(static_cast<Float>(3))), axis,
          ShapeLightKind::Rectangle, Half<Float>(), static_cast<Float>(0.3)
      );
      const auto &shape = *light->shape;
      const auto toCenter = light->position - floor.vertex;
      for (const auto &toPoint : {toCenter, toCenter + shape.tangentU * static_cast<Float>(0.4),
                                  toCenter - shape.tangentV * static_cast<Float>(0.25)}) {
        const auto [density, radiance] = densityAt(*light, floor, toPoint);
        const auto expected = fallingRadiance(-static_cast<double>(dot3(normalize3(toPoint), axis)));
        Assert::IsTrue(density.emits, L"the opening emits", LINE_INFO());
        Assert::IsTrue(density.pdf > Zero<Float>(), L"sampled", LINE_INFO());
        Assert::AreEqual(expected, static_cast<double>(radiance), 1e-3 * expected, L"its radiance", LINE_INFO());
      }
      Assert::IsFalse(
          densityAt(*light, floor, toCenter + shape.tangentU * static_cast<Float>(0.6)).density.emits,
          L"beside the opening", LINE_INFO()
      );
    }

    TEST_METHOD(discAndTubeLightsLightByTheirOutlines) {
      // unshadowed, every shadow ray reaches the shape: the exact irradiance of its outline (ShapeLightGeometry_test
      // checks it), with and without samples; a sphere in between shadows them
      for (const auto kind : {ShapeLightKind::Disc, ShapeLightKind::Tube}) {
        const auto shapeLight = [kind] {
          auto light = std::make_unique<LightInfo>();
          light->position = Float4(static_cast<Float>(0.3), One<Float>(), Zero<Float>(), One<Float>());
          light->emittance = One<RGBS>();
          ShapeLightGeometry shape{};
          shape.kind = kind;
          shape.radius = kind == ShapeLightKind::Disc ? static_cast<Float>(0.4) : static_cast<Float>(0.05);
          shape.halfLength = static_cast<Float>(0.6);
          shape.axis = kind == ShapeLightKind::Disc ? -OneY<Float4>() : OneX<Float4>();
          shape.tangentU = OneZ<Float4>();
          shape.tangentV = cross3(shape.axis, shape.tangentU);
          light->shape = shape;
          return light;
        };
        const auto exact = SpotLightPatch(
                               *shapeLight(), Float4(Zero<Float>(), NegativeOne<Float>(), Zero<Float>(), One<Float>()),
                               Float4(0, 1, 0, 0)
        )
                               .projectedSolidAngle;
        for (const ASizeT samples : {ASizeT{16}, ASizeT{0}}) {
          const auto lit = floorLighting(nothing(), shapeLight(), samples);
          Assert::AreEqual(exact, lit.diffuse, static_cast<Float>(1e-3) * exact, L"its outline", LINE_INFO());
        }
        const auto shadowed = floorLighting(sphereOccluder(static_cast<Float>(0.25)), shapeLight()).diffuse;
        Assert::IsTrue(shadowed < static_cast<Float>(0.9) * exact, L"shadowed", LINE_INFO());
      }
    }

    TEST_METHOD(shapeLightsFirstRaysDecideWhereTheyAgreeWithoutAHighlight) {
      // a disc light and a box's form light seen whole: 4 rays light the floor as all 16 do; a glossy floor's
      // highlight takes all of them
      const auto disc = [] {
        auto light = std::make_unique<LightInfo>();
        light->position = Float4(static_cast<Float>(0.3), One<Float>(), Zero<Float>(), One<Float>());
        light->emittance = One<RGBS>();
        ShapeLightGeometry shape{};
        shape.kind = ShapeLightKind::Disc;
        shape.radius = static_cast<Float>(0.4);
        shape.halfLength = static_cast<Float>(0.6);
        shape.axis = -OneY<Float4>();
        shape.tangentU = OneZ<Float4>();
        shape.tangentV = cross3(shape.axis, shape.tangentU);
        light->shape = shape;
        return light;
      };
      const auto box = [] {
        return formLight(
            std::make_shared<Box>(), Float4(static_cast<Float>(0.3), One<Float>(), Zero<Float>(), One<Float>()),
            Float3(static_cast<Float>(0.2))
        );
      };
      const auto rough = Half<Float>();
      const auto lit = [&](std::unique_ptr<LightInfo> light, const Float F0, const ASizeT firstRays, ASizeT &rays) {
        return floorLighting(nothing(), std::move(light), 16, rough, F0, 0, false, nullptr, firstRays, &rays).diffuse;
      };
      ASizeT all{};
      ASizeT first{};
      const auto discAll = lit(disc(), Zero<Float>(), 0, all);
      const auto discFirst = lit(disc(), Zero<Float>(), 4, first);
      Assert::AreEqual(ASizeT{16}, all, L"disc: all rays", LINE_INFO());
      Assert::AreEqual(ASizeT{4}, first, L"disc: first rays", LINE_INFO());
      Assert::AreEqual(discAll, discFirst, static_cast<Float>(1e-5) * discAll, L"disc: the same light", LINE_INFO());

      const auto boxAll = lit(box(), Zero<Float>(), 0, all);
      const auto boxFirst = lit(box(), Zero<Float>(), 4, first);
      Assert::AreEqual(ASizeT{16}, all, L"box: all rays", LINE_INFO());
      Assert::AreEqual(ASizeT{4}, first, L"box: first rays", LINE_INFO());
      Assert::AreEqual(boxAll, boxFirst, static_cast<Float>(1e-5) * boxAll, L"box: the same light", LINE_INFO());

      lit(disc(), static_cast<Float>(0.04), 4, first);
      Assert::AreEqual(ASizeT{16}, first, L"glossy: all rays", LINE_INFO());
    }

    // A form light of radiance 1 around the position
    static std::unique_ptr<LightInfo>
    formLight(std::shared_ptr<const Form> form, const Float4 &position, const Float3 &scale) {
      auto light = std::make_unique<LightInfo>();
      light->position = position;
      light->emittance = One<RGBS>();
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
          std::make_shared<RoundCone>(Half<Float>(), Half<Float>()), std::make_shared<Torus>(static_cast<Float>(0.2)),
          std::make_shared<Box>()
      };
      const auto floor = Float4(Zero<Float>(), NegativeOne<Float>(), Zero<Float>(), One<Float>());
      for (const auto &form : forms) {
        const auto scale = Float3(static_cast<Float>(0.4));
        const auto light = [&] {
          return formLight(form, Float4(static_cast<Float>(0.3), One<Float>(), Zero<Float>(), One<Float>()), scale);
        };
        const auto exact = light()->form->convex()
            ? SpotLightPatch(*light(), floor, OneY<Float4>()).projectedSolidAngle
            : SurfaceLightView(*light(), floor, OneY<Float4>()).projectedSolidAngle;
        for (const ASizeT samples : {ASizeT{16}, ASizeT{0}}) {
          const auto lit = floorLighting(nothing(), light(), samples);
          Assert::AreEqual(exact, lit.diffuse, static_cast<Float>(1e-3) * exact, L"its irradiance", LINE_INFO());
        }
        const auto shadowed = floorLighting(sphereOccluder(static_cast<Float>(0.25)), light()).diffuse;
        Assert::IsTrue(shadowed < static_cast<Float>(0.9) * exact, L"shadowed", LINE_INFO());
      }
    }

    TEST_METHOD(aCutOutMeshLightLightsAsWhatIsLeftOfIt)
    {
        // a sheet of the side 1 whose material is cut out for u < 1/2 against a sheet of the other half (0.5 by 1,
        // which loads at twice that), and with everything cut out no light
        const auto sheet = [](const std::string& corners)
        {
            const TempFile file{".obj"};
            {
                std::ofstream out{file.path};
                out << corners << "vt 0 0\nvt 1 0\nvt 1 1\nvt 0 1\nusemtl leaf\nf 1/1 2/2 3/3 4/4\n";
            }
            return std::shared_ptr<Mesh>(Mesh::loadFromObjFile(file.str(), nullptr, nullptr));
        };
        const auto lit = [](const std::shared_ptr<Mesh>& mesh, const double offset, const double scale)
        {
            return floorLighting(
                       nothing(),
                       formLight(
                           mesh, Float4(static_cast<Float>(0.3 + offset), One<Float>(), Zero<Float>(), One<Float>()),
                           Float3(static_cast<Float>(scale))
                       ),
                       64
            )
                .diffuse;
        };
        const auto cut = sheet("v -1 0 1\nv 1 0 1\nv 1 0 -1\nv -1 0 -1\n");
        const auto all = lit(cut, 0, 1);
        cut->setCutout(1, std::make_shared<const CutoutMask>(2, 1, std::vector<UInt_8>{UInt_8{0}, UInt_8{255}}));
        const auto half = lit(cut, 0, 1);
        const auto expected = lit(sheet("v -1 0 2\nv 1 0 2\nv 1 0 -2\nv -1 0 -2\n"), 0.25, 0.5);
        Assert::IsTrue(expected < static_cast<Float>(0.7) * all, L"about half of the sheet's", LINE_INFO());
        Assert::AreEqual(expected, half, static_cast<Float>(0.02) * expected, L"that of the half", LINE_INFO());

        cut->setCutout(1, std::make_shared<const CutoutMask>(1, 1, std::vector<UInt_8>{UInt_8{0}}));
        Assert::IsTrue(
            !FormLightGeometry::of(cut, Identity<MFloat4x4>()).has_value(), L"nothing left to glow", LINE_INFO()
        );
    }

    TEST_METHOD(aFineMeshLightLightsAsItsAnalyticForm) {
      // a cylinder as a mesh of 200 sides (796 facets: a tree over them) against the cylinder itself: the floor
      // point's irradiance, its shadow, and its highlight by the shadow rays alone and by both strategies
      std::vector<Float2> outline;
      for (ASizeT side = 0; side < 200; ++side) {
        const auto turn = 2.0 * std::numbers::pi * static_cast<double>(side) / 200.0;
        outline.emplace_back(static_cast<Float>(std::cos(turn)), static_cast<Float>(std::sin(turn)));
      }
      const std::shared_ptr<const Form> mesh(Mesh::buildLoftMesh(outline, outline));
      const std::shared_ptr<const Form> cylinder = std::make_shared<CappedCone>(One<Float>(), One<Float>());
      const auto scale = Float3(static_cast<Float>(0.4));
      const auto above = Float4(static_cast<Float>(0.3), One<Float>(), Zero<Float>(), One<Float>());
      Assert::IsTrue(
          std::holds_alternative<FacetTreeEmitter>(formLight(mesh, above, scale)->form->emitter), L"a tree",
          LINE_INFO()
      );
      const auto exact = floorLighting(nothing(), formLight(cylinder, above, scale), 1024).diffuse;
      const auto lit = floorLighting(nothing(), formLight(mesh, above, scale), 1024).diffuse;
      Assert::AreEqual(exact, lit, static_cast<Float>(0.03) * exact, L"its irradiance", LINE_INFO());
      const auto few = floorLighting(nothing(), formLight(mesh, above, scale), 16).diffuse;
      Assert::AreEqual(exact, few, static_cast<Float>(0.15) * exact, L"with 16 rays", LINE_INFO());
      const auto shadowed = floorLighting(sphereOccluder(static_cast<Float>(0.25)), formLight(mesh, above, scale), 64);
      Assert::IsTrue(shadowed.diffuse < static_cast<Float>(0.9) * exact, L"shadowed", LINE_INFO());

      // in the floor point's reflection, 3 away
      const auto reflection = normalize3(Float4(Zero<Float>(), One<Float>(), Two<Float>(), Zero<Float>()));
      const auto floor = Float4(Zero<Float>(), NegativeOne<Float>(), Zero<Float>(), One<Float>());
      const auto mirrored = oneW(floor + reflection * Float4(static_cast<Float>(3)));
      const auto highlightScale = Float3(static_cast<Float>(0.6));
      constexpr ASizeT GlossyRays = 512;
      constexpr ASizeT ShadowRays = 1024;
      const auto roughness = static_cast<Float>(0.4);
      const auto meshLight = formLight(mesh, mirrored, highlightScale);
      const auto cylinderLight = formLight(cylinder, mirrored, highlightScale);
      const auto fromCenter = zeroW(floor - meshLight->position);
      const auto distanceTo = [&](const Float4 &L) {
        const auto distance = meshLight->form->distance(fromCenter, L);
        return distance < static_cast<Float>(1e6) ? distance : NegativeOne<Float>();
      };
      const auto analytic = floorLighting(
                                formEmitter(*cylinderLight, highlightScale),
                                formLight(cylinder, mirrored, highlightScale), ShadowRays, roughness, One<Float>()
      )
                                .specular;
      const auto alone = floorLighting(
                             formEmitter(*meshLight, highlightScale), formLight(mesh, mirrored, highlightScale),
                             ShadowRays, roughness, One<Float>()
      )
                             .specular;
      Assert::AreEqual(analytic, alone, static_cast<Float>(0.05) * analytic, L"its highlight", LINE_INFO());
      const auto shadowPart = floorLighting(
                                  formEmitter(*meshLight, highlightScale), formLight(mesh, mirrored, highlightScale),
                                  ShadowRays, roughness, One<Float>(), GlossyRays
      )
                                  .specular;
      const auto glossy = glossyPart(*meshLight, roughness, GlossyRays, ShadowRays, distanceTo);
      Assert::IsTrue(shadowPart < alone, L"the glossy rays take a part", LINE_INFO());
      Assert::AreEqual(
          static_cast<double>(alone),
          static_cast<double>(shadowPart) + glossy * static_cast<double>(multipleScattering(y(Float4(Zero<Float>(), y(reflection), -z(reflection), Zero<Float>())), roughness)),
          0.05 * static_cast<double>(alone), L"both strategies", LINE_INFO()
      );
    }

    TEST_METHOD(aFormLightHidesItsOwnParts) {
      // a torus seen from a little below its plane: its near side hides a part of its far one, which its emitter does
      const auto scale = Float3(static_cast<Float>(0.8));
      const auto torus = std::make_shared<Torus>(static_cast<Float>(0.25));
      auto light = formLight(
          torus, Float4(Zero<Float>(), static_cast<Float>(-0.6), static_cast<Float>(2.5), One<Float>()), scale
      );
      const auto floor = Float4(Zero<Float>(), NegativeOne<Float>(), Zero<Float>(), One<Float>());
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
          if (light->form->glowsAt(
                  zeroW(floor - light->position), direction, distances[lane], static_cast<Float>(1e-3)
              )) {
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
        return formLight(
            std::make_shared<Torus>(static_cast<Float>(0.2)),
            Float4(static_cast<Float>(0.3), One<Float>(), Zero<Float>(), One<Float>()), Float3(static_cast<Float>(0.4))
        );
      };
      const auto tube = [] {
        auto light = std::make_unique<LightInfo>();
        light->position = Float4(static_cast<Float>(0.3), One<Float>(), Zero<Float>(), One<Float>());
        light->emittance = One<RGBS>();
        light->shape = ShapeLightGeometry();
        light->shape->kind = ShapeLightKind::Tube;
        light->shape->axis = OneX<Float4>();
        light->shape->tangentU = OneZ<Float4>();
        light->shape->tangentV = OneY<Float4>();
        light->shape->radius = static_cast<Float>(0.1);
        light->shape->halfLength = Half<Float>();
        return light;
      };
      for (const auto isRing : {true, false}) {
        Scene scene{};
        scene.getSceneObjects().push_back(occluder(
            std::make_unique<Sphere>(), Float3(static_cast<Float>(0.1)),
            Float3(static_cast<Float>(0.15), Zero<Float>(), Zero<Float>())
        ));
        scene.buildSceneGraph();
        scene.getLights().push_back(isRing ? ring() : tube());
        for (auto i = 0; i < 4; ++i) {
          auto below = isRing ? ring() : tube();
          below->position = Float4(Zero<Float>(), NegativeTwo<Float>(), Zero<Float>(), One<Float>());
          scene.getLights().push_back(std::move(below));
        }
        const auto context = scene.createSpectralContext(spectral::LAMBDA_MIN + Half<Float>() * spectral::LAMBDA_RANGE);
        SceneIntersection floor{};
        floor.vertex = Float4(Zero<Float>(), NegativeOne<Float>(), Zero<Float>(), One<Float>());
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
                RayCast{
                    Ray{Float4(Zero<Float>(), Zero<Float>(), NegativeTwo<Float>(), One<Float>()),
                        normalize3(Float4(Zero<Float>(), NegativeOne<Float>(), Two<Float>(), Zero<Float>()))},
                    Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(100)
                },
                nullptr, 0, One<Float>(), &context
            };
            incident.seed = deriveSeed(7, hit);
            incident.strataSeed = incident.seed;
            incident.diffuseBounce = diffuseBounce;
            const auto lighting = scene.sampleLighting(
                incident, Float4(static_cast<Float>(1e-6)), Half<Float>(), brdf::SpecularFresnel(), floor, 2, 0, 0,
                shadowCache, statistics
            );
            const auto diffuse = horizontalSum(lighting.diffuse.data) / static_cast<Float>(8);
            sum += static_cast<double>(diffuse);
            dark += diffuse > Zero<Float>() ? 0 : 1;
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
          std::make_shared<RoundCone>(Half<Float>(), Half<Float>()), std::make_shared<Torus>(static_cast<Float>(0.2)),
          std::make_shared<Box>()
      };
      const auto reflection = normalize3(Float4(Zero<Float>(), One<Float>(), Two<Float>(), Zero<Float>()));
      const auto V = Float4(Zero<Float>(), y(reflection), -z(reflection), Zero<Float>());
      const auto floor = Float4(Zero<Float>(), NegativeOne<Float>(), Zero<Float>(), One<Float>());
      constexpr ASizeT GlossyRays = 512;
      constexpr ASizeT ShadowRays = 1024;
      const auto scale = Float3(static_cast<Float>(0.6));
      for (const auto &form : forms) {
        const auto light = [&] {
          return formLight(form, oneW(floor + reflection * Float4(static_cast<Float>(3))), scale);
        };
        const auto lightInfo = light();
        const auto fromCenter = zeroW(floor - lightInfo->position);
        const auto distanceTo = [&](const Float4 &L) {
          const auto distance = lightInfo->form->distance(fromCenter, L);
          return distance < static_cast<Float>(1e6) ? distance : NegativeOne<Float>();
        };
        for (const auto roughness : floatArray({0.1, 0.4})) {
          constexpr int Steps = 500;
          const auto versine =
              One<Float>()
              - std::sqrt(
                  One<Float>() - sqr(static_cast<Float>(0.6) * std::sqrt(static_cast<Float>(3)) / static_cast<Float>(3))
              );
          const auto frame = tangentFrame(reflection);
          auto reference = 0.0;
          for (auto i = 0; i < Steps; ++i) {
            const auto cosine = One<Float>() - versine * (static_cast<Float>(i) + Half<Float>()) / Steps;
            const auto across = std::sqrt(One<Float>() - cosine * cosine);
            for (auto j = 0; j < Steps; ++j) {
              const auto turn = Two<Float>() * Pi<Float>() * (static_cast<Float>(j) + Half<Float>()) / Steps;
              const auto L = Float4(across * std::cos(turn), across * std::sin(turn), cosine, Zero<Float>()) * frame;
              if (y(L) > Zero<Float>() && distanceTo(L) > Zero<Float>()) {
                reference += static_cast<double>(
                    brdf::evaluateGGX_DG(y(V), y(L), y(normalize3(V + L)), roughness) * y(L)
                );
              }
            }
          }
          const auto compensation = multipleScattering(y(V), roughness);
          reference *= 2.0 * std::numbers::pi * versine / (static_cast<double>(Steps) * Steps) * compensation;

          const auto alone =
              floorLighting(formEmitter(*lightInfo, scale), light(), ShadowRays, roughness, One<Float>()).specular;
          const auto shadowPart =
              floorLighting(formEmitter(*lightInfo, scale), light(), ShadowRays, roughness, One<Float>(), GlossyRays)
                  .specular;
          const auto glossy = glossyPart(*lightInfo, roughness, GlossyRays, ShadowRays, distanceTo);
          Assert::AreEqual(reference, static_cast<double>(alone), 0.04 * reference, L"shadow rays alone", LINE_INFO());
          Assert::IsTrue(shadowPart < alone, L"the glossy rays take a part", LINE_INFO());
          Assert::AreEqual(
              reference, shadowPart + glossy * compensation, 0.04 * reference, L"both parts", LINE_INFO()
          );
          // a rough approximation without samples
          const auto representative = floorLighting(nothing(), light(), 0, roughness, One<Float>()).specular;
          Assert::IsTrue(
              representative > 0.1 * reference && representative < 2.5 * reference, L"without samples", LINE_INFO()
          );
        }
      }
    }

    TEST_METHOD(aMirroredHullAddsTheLightOfItsBounces) {
      // emitter 0.1, shutter 0.3, a grey mirror of 0.8: a pyramid by its mirror images (exact, up to 3 bounces) and
      // samples traced beyond them, a cone by traced samples; in a short hull and in a long one with many bounces
      for (const auto &[cone, length] :
           {std::pair{false, One<Float>()}, std::pair{true, One<Float>()}, std::pair{false, static_cast<Float>(4)},
            std::pair{true, static_cast<Float>(4)}}) {
        auto light = spotLight(Two<Float>(), static_cast<Float>(0.1));
        auto &spot = *light->spot;
        spot.length = length;
        if (!cone) {
          spot.emitterShape = SpotShape::Rectangle;
          spot.shutterShape = SpotShape::Rectangle;
        }
        spot.buildHull(zeroW(Float4(static_cast<Float>(0.8))));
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

    TEST_METHOD(aMirroredHullsBouncesAddToTheHighlightWithoutSamples) {
      // a cone's traced bounces from the same points of the opening everywhere: a rough surface's highlight from
      // each of them, more than the black hull's and about what the shadow rays give
      const auto roughness = static_cast<Float>(0.3);
      const auto F0 = static_cast<Float>(0.04);
      const auto mirrored = [] {
        auto light = spotLight(Two<Float>(), static_cast<Float>(0.1));
        light->spot->length = One<Float>();
        light->spot->buildHull(zeroW(Float4(static_cast<Float>(0.8))));
        return light;
      };
      auto black = spotLight(Two<Float>(), static_cast<Float>(0.1));
      black->spot->length = One<Float>();
      const auto blackHull = floorLighting(nothing(), std::move(black), 0, roughness, F0).specular;
      const auto whitted = floorLighting(nothing(), mirrored(), 0, roughness, F0).specular;
      const auto sampled = floorLighting(nothing(), mirrored(), 4096, roughness, F0).specular;
      Assert::IsTrue(blackHull > Zero<Float>(), L"the emitter's highlight", LINE_INFO());
      Assert::IsTrue(whitted > static_cast<Float>(1.2) * blackHull, L"the bounces add to it", LINE_INFO());
      Assert::AreEqual(sampled, whitted, static_cast<Float>(0.15) * sampled, L"as the shadow rays' highlight", LINE_INFO());
    }

    TEST_METHOD(aColouredGoboLightsAsAGelOfItsColour) {
      // a gobo of one colour all over against a gel of that colour, for an emitter with and without shadow rays and for
      // a point emitter
      const auto color =
          Float4(static_cast<Float>(0.9), static_cast<Float>(0.3), static_cast<Float>(0.1), Zero<Float>());
      auto image = std::make_unique<HDRImage>(Size2(2, 2));
      for (ASizeT index = 0; index < 4; ++index) {
        (*image)[index] = color;
      }
      const auto gobo = std::make_shared<const SpotGobo>(std::move(image));
      for (const auto &[radius, samples] :
           {std::pair{static_cast<Float>(0.1), ASizeT{16}}, std::pair{static_cast<Float>(0.1), ASizeT{0}},
            std::pair{Zero<Float>(), ASizeT{16}}}) {
        const auto lit = [&, emitterRadius = radius, sampleCount = samples](const bool gel, const bool mirrored) {
          auto light = spotLight(Two<Float>(), emitterRadius);
          light->gel = gel ? color : light->gel;
          light->spot->gobo = gel ? nullptr : gobo;
          if (mirrored) {
            light->spot->buildHull(zeroW(Float4(static_cast<Float>(0.8))));
          }
          return floorLighting(nothing(), std::move(light), sampleCount);
        };
        for (const auto mirrored : {false, true}) {
          const auto gel = lit(true, mirrored);
          const auto shaped = lit(false, mirrored);
          Assert::IsTrue(gel.diffuse > Zero<Float>(), L"lit", LINE_INFO());
          Assert::AreEqual(
              gel.diffuse, shaped.diffuse, static_cast<Float>(2e-3) * gel.diffuse, L"the gel's light", LINE_INFO()
          );
        }
      }
    }

    TEST_METHOD(anAreaLightsFirstRaysDecideWhereTheyAgree) {
      // a sphere light above the floor point behind an opaque sphere: a speck that hides nothing, one that hides all
      // of the light, one that hides a part. With 4 first rays the seen and the hidden light take 4 rays and light
      // as with all 16; the part takes all 16
      const auto opaque = Zero<Float4>();
      const auto lit = [&](const Float sphereRadius, const Float lightRadius, const ASizeT firstRays, ASizeT &rays) {
        return diffuseBelowSphere(opaque, RefractionIndices::Vacuum, sphereRadius, lightRadius, 16, firstRays, &rays);
      };
      ASizeT all{};
      ASizeT first{};

      const auto seen = lit(static_cast<Float>(1e-4), static_cast<Float>(0.3), 0, all);
      const auto seenFirst = lit(static_cast<Float>(1e-4), static_cast<Float>(0.3), 4, first);
      Assert::AreEqual(ASizeT{16}, all, L"seen: all rays", LINE_INFO());
      Assert::AreEqual(ASizeT{4}, first, L"seen: first rays", LINE_INFO());
      Assert::IsTrue(seen > Zero<Float>(), L"seen: lit", LINE_INFO());
      Assert::AreEqual(seen, seenFirst, static_cast<Float>(1e-5) * seen, L"seen: the same light", LINE_INFO());

      const auto hiddenFirst = lit(static_cast<Float>(0.9), static_cast<Float>(0.1), 4, first);
      // the shadow cache's occluder answers the rays after the first, which aren't counted
      Assert::IsTrue(first <= ASizeT{4}, L"hidden: first rays", LINE_INFO());
      Assert::AreEqual(Zero<Float>(), hiddenFirst, L"hidden: no light", LINE_INFO());

      const auto part = lit(static_cast<Float>(0.3), static_cast<Float>(1.5), 0, all);
      const auto partFirst = lit(static_cast<Float>(0.3), static_cast<Float>(1.5), 4, first);
      // (the shadow cache answers some without counting them)
      Assert::AreEqual(all, first, L"part: all rays", LINE_INFO());
      Assert::IsTrue(first > ASizeT{4}, L"part: more than the first rays", LINE_INFO());
      Assert::IsTrue(part > Zero<Float>() && part < seen * static_cast<Float>(30), L"part: lit", LINE_INFO());
      Assert::AreEqual(part, partFirst, L"part: the same light", LINE_INFO());
    }

    TEST_METHOD(lightCutoffReadsTheImportanceNotTheVisibilityIndex) {
      // One of 64 glossy rays has the visibility index 1/64 but estimates the whole reflection (importance 1): the
      // light of 1/16 stays above its cutoff. A ray of the importance 1/64 has the cutoff 64/512 and skips it.
      const auto glossyRay = dimLightFor(static_cast<Float>(1.0 / 64.0), One<Float>());
      const auto dimRay = dimLightFor(static_cast<Float>(1.0 / 64.0), static_cast<Float>(1.0 / 64.0));
      Assert::IsTrue(glossyRay > static_cast<Float>(0.01), L"one of 64 glossy rays gets the dim light", LINE_INFO());
      Assert::AreEqual(Zero<Float>(), dimRay, static_cast<Float>(1e-6), L"a ray that dim skips it", LINE_INFO());
    }

    TEST_METHOD(surfacesSeenFromInsideGetNoLightFromOutside) {
      // the floor point of floorLighting seen from below, whose shadow rays meet nothing
      const auto pointLight = [] {
        auto light = std::make_unique<LightInfo>();
        light->position = Float4(Zero<Float>(), Two<Float>(), Zero<Float>(), One<Float>());
        light->emittance = One<RGBS>();
        return light;
      };
      const auto sphereLight = [&pointLight] {
        auto light = pointLight();
        light->radius = Half<Float>();
        return light;
      };
      for (const auto fromInside : {false, true}) {
        const auto message = fromInside ? L"from inside" : L"from outside";
        std::unique_ptr<LightInfo> lights[] = {pointLight(), sphereLight(), squareLight(Half<Float>(), Two<Float>())};
        for (auto &light : lights) {
          const auto lighting =
              floorLighting(nothing(), std::move(light), 16, Half<Float>(), static_cast<Float>(0.04), 0, fromInside);
          Assert::AreEqual(!fromInside, lighting.diffuse > Zero<Float>(), message, LINE_INFO());
          Assert::AreEqual(!fromInside, lighting.specular > Zero<Float>(), message, LINE_INFO());
        }
      }
    }

    TEST_METHOD(opaqueSphereCastsFullShadow) {
      Assert::AreEqual(
          Zero<Float>(), diffuseBelowSphere(Zero<Float4>(), RefractionIndices::Glass), static_cast<Float>(1e-6),
          L"no light", LINE_INFO()
      );
    }

    TEST_METHOD(clearGlassSphereLetsTheFresnelTransmissionThrough) {
      // the shadow ray passes the sphere's center at normal incidence: (1 - R0)^2 with R0 = (0.5 / 2.5)^2 for glass
      const auto clear = diffuseBelowSphere(zeroW(Float4(static_cast<Float>(1e6))), OneHalf<Float>());
      const auto lit = diffuseBelowSphere(zeroW(Float4(static_cast<Float>(1e6))), RefractionIndices::Vacuum);
      Assert::IsTrue(lit > Zero<Float>(), L"a vacuum sphere lets all light through", LINE_INFO());
      Assert::AreEqual(
          static_cast<Float>(0.96 * 0.96), clear / lit, static_cast<Float>(1e-3),
          L"Fresnel transmission of entry and exit", LINE_INFO()
      );
    }

    TEST_METHOD(anOpaqueObjectBehindAPaneOrInsideGlassCastsItsShadow) {
      // the shadow ray enters the disc, which it never leaves, or the sphere, which it leaves behind what lies inside
      // it
      const auto small = Float3(static_cast<Float>(0.3));
      const auto lightingOf = [](std::unique_ptr<SceneObject> glass, std::unique_ptr<SceneObject> other) {
        std::vector<std::unique_ptr<SceneObject>> objects;
        objects.push_back(std::move(glass));
        objects.push_back(std::move(other));
        return lightingThrough(std::move(objects)).front();
      };
      const auto pane = [] { return clearGlass(std::make_unique<Disc>(), One<Float3>(), Zero<Float3>()); };
      const auto ball = [] {
        return clearGlass(std::make_unique<Sphere>(), Float3(static_cast<Float>(0.8)), Zero<Float3>());
      };
      const auto stone = [&small](const Float height) {
        return occluder(std::make_unique<Sphere>(), small, Float3(Zero<Float>(), height, Zero<Float>()));
      };
      Assert::IsTrue(lightingOf(pane(), nothing()) > Zero<Float>(), L"a pane alone lets light pass", LINE_INFO());
      Assert::AreEqual(Zero<Float>(), lightingOf(pane(), stone(One<Float>())), L"behind the pane", LINE_INFO());
      const auto throughBall = lightingOf(ball(), nothing());
      Assert::IsTrue(throughBall > Zero<Float>(), L"a ball alone lets light pass", LINE_INFO());
      Assert::AreEqual(Zero<Float>(), lightingOf(ball(), stone(Zero<Float>())), L"inside the ball", LINE_INFO());
      // what lets light pass itself in there doesn't take any
      auto dropInside = clearGlass(std::make_unique<Sphere>(), small, Zero<Float3>());
      Assert::AreEqual(
          throughBall, lightingOf(ball(), std::move(dropInside)), static_cast<Float>(1e-6), L"a drop in the ball",
          LINE_INFO()
      );
    }

    TEST_METHOD(lightReachesWhatLiesInWater) {
      // the floor point 1.5 below the surface of a pool, or of a lake without an end: the light passes the surface once
      // and the water down to the point
      const auto length = Two<Float>();
      const auto depth = OneHalf<Float>();
      const auto lightingOf = [](std::unique_ptr<SceneObject> water) {
        std::vector<std::unique_ptr<SceneObject>> objects;
        objects.push_back(std::move(water));
        return lightingThrough(std::move(objects)).front();
      };
      const auto absorbing = zeroW(Float4(length));
      auto pool = occluder(
          std::make_unique<Box>(), Float3(Two<Float>()), Float3(Zero<Float>(), -OneHalf<Float>(), Zero<Float>()),
          absorbing, OneHalf<Float>()
      );
      auto lake = occluder(
          std::make_unique<Plane>(), One<Float3>(), Float3(Zero<Float>(), Half<Float>(), Zero<Float>()), absorbing,
          OneHalf<Float>()
      );
      lake->rotate(Float3(static_cast<Float>(-90), Zero<Float>(), Zero<Float>()));
      const auto dry = lightingOf(nothing());
      const auto expected = static_cast<Float>(0.96) * std::exp(-depth / length);
      const auto tolerance = static_cast<Float>(2e-3);
      Assert::AreEqual(expected, lightingOf(std::move(pool)) / dry, tolerance, L"a pool", LINE_INFO());
      Assert::AreEqual(expected, lightingOf(std::move(lake)) / dry, tolerance, L"a lake", LINE_INFO());
    }

    TEST_METHOD(aCachedOccludersGlassPartIsNoShadow) {
      // an object with an opaque part, whose shadow the first point is in, and a pane, through which the second point
      // is lit: the cache remembers the object, not that all of it is opaque
      const auto window = [] {
        TransformInfo wall;
        wall.scale = Float3(One<Float>(), static_cast<Float>(0.1), One<Float>());
        wall.translation = Float3(NegativeOne<Float>(), Zero<Float>(), Zero<Float>());
        TransformInfo pane;
        pane.scale = wall.scale;
        pane.translation = Float3(static_cast<Float>(1.1), Zero<Float>(), Zero<Float>());
        auto glassPart = CSGOperand(std::make_unique<Box>(), pane);
        glassPart.setMaterial(One<UInt_32>());
        auto object = occluder(
            std::make_unique<CSGNode>(
                CSGOperation::Union, CSGOperand(std::make_unique<Box>(), wall), std::move(glassPart)
            ),
            One<Float3>(), Zero<Float3>()
        );
        const auto none = Zero<Float4>();
        ObjectShader::Material glass;
        glass.diffusion = std::make_unique<Resources::ConstMaterialShader>(none);
        glass.reflectance = std::make_unique<Resources::ConstMaterialShader>(zeroW(One<Float4>()));
        glass.specular = std::make_unique<Resources::ConstMaterialShader>(none);
        glass.roughness = std::make_unique<Resources::ConstMaterialShader>(none);
        glass.emittance = std::make_unique<Resources::ConstMaterialShader>(none);
        glass.transmittance =
            std::make_unique<Resources::ConstMaterialShader>(zeroW(Float4(static_cast<Float>(1e6))));
        glass.refractionEta = std::make_unique<Resources::ConstMaterialShader>(
            RefractionIndices::refractionEta(RefractionIndices::Vacuum, RefractionIndices::Glass)
        );
        std::vector<ObjectShader::Material> operands;
        operands.push_back(std::move(glass));
        object->setOperandMaterials(std::move(operands));
        std::vector<std::unique_ptr<SceneObject>> objects;
        objects.push_back(std::move(object));
        return objects;
      };
      const auto alone = lightingThrough(window(), {1.5});
      const auto afterTheShadow = lightingThrough(window(), {-1.0, 1.5});
      Assert::IsTrue(alone.front() > Zero<Float>(), L"lit through the pane", LINE_INFO());
      Assert::AreEqual(Zero<Float>(), afterTheShadow[0], L"behind the wall", LINE_INFO());
      Assert::AreEqual(alone.front(), afterTheShadow[1], L"with the wall's object in the cache", LINE_INFO());
    }

    TEST_METHOD(diffusingGlassLetsWhatItsDiffusionLeavesPass) {
      // the shadow ray through a clear glass sphere of the diffusion 0.5: each face lets half pass
      const auto pointLightAbove = [] {
        auto light = std::make_unique<LightInfo>();
        light->position = Float4(Zero<Float>(), Two<Float>(), Zero<Float>(), One<Float>());
        light->emittance = One<RGBS>();
        return light;
      };
      const auto glass = [](const Float diffusion) {
        auto object = occluder(std::make_unique<Sphere>(), Half<Float3>(), Zero<Float3>(),
                               zeroW(Float4(static_cast<Float>(1e6))));
        object->setDiffusionShader(
            std::make_unique<Resources::ConstMaterialShader>(Float4(diffusion, diffusion, diffusion, Zero<Float>())));
        return object;
      };
      const auto clear = floorLighting(glass(Zero<Float>()), pointLightAbove()).diffuse;
      const auto diffusing = floorLighting(glass(Half<Float>()), pointLightAbove()).diffuse;
      Assert::IsTrue(clear > Zero<Float>(), L"lit", LINE_INFO());
      Assert::AreEqual(
          sqr(One<Float>() - Half<Float>()), diffusing / clear, static_cast<Float>(1e-3), L"half at each face",
          LINE_INFO()
      );
    }

    TEST_METHOD(diffuseBaseGetsWhatTheSpecularLobeLeavesAtTheLightsDirection) {
      // a point light 60 degrees off the floor's normal: a lobe of F0 0.04 above the diffuse base leaves it 1 - E of
      // the lobe's directional albedo at cos 60 (Kelemen and Szirmay-Kalos 2001)
      const auto pointLightAside = [] {
        auto light = std::make_unique<LightInfo>();
        light->position =
            Float4(Zero<Float>(), NegativeOne<Float>(), Zero<Float>(), One<Float>())
            + Float4(static_cast<Float>(0.866025), Half<Float>(), Zero<Float>(), Zero<Float>()) * Two<Float4>();
        light->emittance = One<RGBS>();
        return light;
      };
      const auto bare = floorLighting(nothing(), pointLightAside(), 16, static_cast<Float>(0.3), Zero<Float>()).diffuse;
      const auto coated =
          floorLighting(nothing(), pointLightAside(), 16, static_cast<Float>(0.3), static_cast<Float>(0.04)).diffuse;
      const auto share =
          One<Float>()
          - x1(opaqueLobe(static_cast<Float>(0.04)).directionalAlbedo(Half<Float>(), static_cast<Float>(0.3)));
      Assert::IsTrue(share < static_cast<Float>(0.99), L"the lobe reflects a share", LINE_INFO());
      Assert::AreEqual(share, coated / bare, static_cast<Float>(1e-3), L"what it leaves", LINE_INFO());
    }

    TEST_METHOD(pointLightIrradianceFallsAsTheInverseSquareOfTheDistance) {
      // a white point light straight above the floor point at the heights 1, 2 and 4
      const auto irradianceAt = [](const Float height) {
        auto light = std::make_unique<LightInfo>();
        light->position = Float4(Zero<Float>(), NegativeOne<Float>() + height, Zero<Float>(), One<Float>());
        light->emittance = One<RGBS>();
        return floorLighting(nothing(), std::move(light)).diffuse;
      };
      const auto atOne = irradianceAt(One<Float>());
      Assert::IsTrue(atOne > Half<Float>(), L"lit", LINE_INFO());
      Assert::AreEqual(
          atOne / static_cast<Float>(4), irradianceAt(Two<Float>()), static_cast<Float>(1e-5) * atOne, L"twice as far",
          LINE_INFO()
      );
      Assert::AreEqual(
          atOne / static_cast<Float>(16), irradianceAt(static_cast<Float>(4)), static_cast<Float>(1e-5) * atOne,
          L"four times as far", LINE_INFO()
      );
    }

    TEST_METHOD(directionalLightIrradianceIsItsEmittanceTimesTheCosine) {
      // a directional light's emittance is its irradiance on a surface facing it, the same everywhere: from 60 degrees
      // off the floor's normal it gives half of it
      const auto irradianceFrom = [](const Float4 &direction) {
        auto light = std::make_unique<LightInfo>();
        light->direction = direction;
        light->emittance = One<RGBS>();
        return floorLighting(nothing(), std::move(light)).diffuse;
      };
      const auto overhead = irradianceFrom(OneY<Float4>());
      const auto pointLight = [] {
        auto light = std::make_unique<LightInfo>();
        light->position = OneW<Float4>();
        light->emittance = One<RGBS>();
        return floorLighting(nothing(), std::move(light)).diffuse;
      }();
      Assert::AreEqual(
          pointLight, overhead, static_cast<Float>(1e-5) * overhead, L"as a point light of the intensity at 1",
          LINE_INFO()
      );
      Assert::AreEqual(
          Half<Float>() * overhead,
          irradianceFrom(Float4(static_cast<Float>(0.866025), Half<Float>(), Zero<Float>(), Zero<Float>())),
          static_cast<Float>(1e-4) * overhead, L"half from 60 degrees", LINE_INFO()
      );
    }

    TEST_METHOD(directionalLightCastsSoftShadowsOfItsAngularSize) {
      // a sphere of radius 0.5 just beside the vertical over the floor point, a light straight above of the angular
      // radius 0.1: with samples, the point is in the penumbra; without, its single ray passes (a hard shadow)
      const auto lit = [](const ASizeT samples) {
        auto light = std::make_unique<LightInfo>();
        light->direction = OneY<Float4>();
        light->setAngularRadius(static_cast<Float>(0.1));
        light->emittance = One<RGBS>();
        return floorLighting(
                   occluder(
                       std::make_unique<Sphere>(), Half<Float3>(),
                       Float3(static_cast<Float>(0.52), Zero<Float>(), Zero<Float>())
                   ),
                   std::move(light), samples
        )
            .diffuse;
      };
      const auto unshadowed = [] {
        auto light = std::make_unique<LightInfo>();
        light->direction = OneY<Float4>();
        light->emittance = One<RGBS>();
        return floorLighting(nothing(), std::move(light)).diffuse;
      }();
      const auto penumbra = lit(64) / unshadowed;
      Assert::IsTrue(
          penumbra > static_cast<Float>(0.2) && penumbra < static_cast<Float>(0.8), L"a penumbra", LINE_INFO()
      );
      Assert::AreEqual(
          One<Float>(), lit(0) / unshadowed, static_cast<Float>(1e-5), L"hard without samples", LINE_INFO()
      );
    }

    TEST_METHOD(aDirectionalLightThatShowsItsDiscLeavesMirrorsToIt) {
      // a light along the mirror direction of floorLighting's view: a mirror shows its disc where the background does
      // (LightInfo::showsDisc) instead of taking its highlight; rough surfaces keep the highlight
      const auto specular = [](const bool showsDisc, const Float roughness) {
        auto light = std::make_unique<LightInfo>();
        light->direction = normalize3(Float4(Zero<Float>(), One<Float>(), Two<Float>(), Zero<Float>()));
        light->setAngularRadius(static_cast<Float>(0.05));
        light->emittance = One<RGBS>();
        light->showsDisc = showsDisc;
        return floorLighting(nothing(), std::move(light), 16, roughness, One<Float>()).specular;
      };
      Assert::IsTrue(specular(false, Zero<Float>()) > Zero<Float>(), L"a highlight without the disc", LINE_INFO());
      Assert::AreEqual(Zero<Float>(), specular(true, Zero<Float>()), L"the mirror shows the disc", LINE_INFO());
      const auto rough = static_cast<Float>(0.3);
      Assert::AreEqual(specular(false, rough), specular(true, rough), L"rough surfaces keep it", LINE_INFO());
      // a moon that the background draws alike
      const auto drawn = [](const Float roughness) {
        auto light = std::make_unique<LightInfo>();
        light->direction = normalize3(Float4(Zero<Float>(), One<Float>(), Two<Float>(), Zero<Float>()));
        light->setAngularRadius(static_cast<Float>(0.05));
        light->emittance = One<RGBS>();
        light->drawnByBackground = true;
        return floorLighting(nothing(), std::move(light), 16, roughness, One<Float>()).specular;
      };
      Assert::AreEqual(Zero<Float>(), drawn(Zero<Float>()), L"the mirror shows the moon", LINE_INFO());
      Assert::AreEqual(specular(false, rough), drawn(rough), L"rough surfaces keep its highlight", LINE_INFO());
    }

    TEST_METHOD(sphereLightCastsSoftShadows) {
      // seen from the floor point, the occluder of radius 0.25 covers 14.5 degrees around the light's center, the
      // light of radius 1 reaches out to 19.5 degrees: a penumbra
      const auto clear = zeroW(Float4(static_cast<Float>(1e6)));
      const auto lit = diffuseBelowSphere(clear, RefractionIndices::Vacuum, static_cast<Float>(0.25), One<Float>());
      const auto penumbra =
          diffuseBelowSphere(Zero<Float4>(), RefractionIndices::Glass, static_cast<Float>(0.25), One<Float>());
      const auto umbra =
          diffuseBelowSphere(Zero<Float4>(), RefractionIndices::Glass, static_cast<Float>(0.25), Zero<Float>());
      Assert::AreEqual(
          Zero<Float>(), umbra, static_cast<Float>(1e-6), L"a point light leaves a hard shadow", LINE_INFO()
      );
      Assert::IsTrue(
          penumbra > static_cast<Float>(0.1) * lit && penumbra < static_cast<Float>(0.9) * lit,
          L"the sphere light is partly hidden", LINE_INFO()
      );
    }

    TEST_METHOD(sphereLightWithoutSamplesCastsHardShadows) {
      // one shadow ray to the light's nearest point, which the occluder hides
      const auto lit = diffuseBelowSphere(
          zeroW(Float4(static_cast<Float>(1e6))), RefractionIndices::Vacuum, static_cast<Float>(0.25),
          One<Float>(), 0
      );
      const auto shadowed = diffuseBelowSphere(
          Zero<Float4>(), RefractionIndices::Glass, static_cast<Float>(0.25), One<Float>(), 0
      );
      Assert::IsTrue(lit > Zero<Float>(), L"lit without an occluder", LINE_INFO());
      Assert::AreEqual(Zero<Float>(), shadowed, static_cast<Float>(1e-6), L"a hard shadow", LINE_INFO());
    }

    TEST_METHOD(aFilmTakesItsReflectionFromAShadowRayAtEachFace) {
      // the shadow ray through the middle of a glass sphere under a film of index 2, a quarter of 550 nm thick: each
      // face lets what the film reflects of each wavelength at normal incidence pass
      const auto pointLightAbove = [] {
        auto light = std::make_unique<LightInfo>();
        light->position = Float4(Zero<Float>(), Two<Float>(), Zero<Float>(), One<Float>());
        light->emittance = One<RGBS>();
        return light;
      };
      const auto index = Two<Float>();
      const auto glass = [index](const Float thickness) {
        auto object = occluder(std::make_unique<Sphere>(), Half<Float3>(), Zero<Float3>(),
                               zeroW(Float4(static_cast<Float>(1e6))));
        object->setRefractionEtaShader(std::make_unique<Resources::ConstMaterialShader>(
            RefractionIndices::refractionEta(RefractionIndices::Vacuum, RefractionIndices::Glass)
        ));
        if (thickness > Zero<Float>()) {
          object->setFilm(std::make_unique<Resources::ConstMaterialShader>(Float4(thickness)), index);
        }
        return object;
      };
      const auto thickness = static_cast<Float>(550.0 / 8.0);
      const auto open = floorLighting(nothing(), pointLightAbove()).diffuse;
      const auto filmed = floorLighting(glass(thickness), pointLightAbove()).diffuse;

      const Scene scene{};
      const auto context = scene.createSpectralContext(spectral::LAMBDA_MIN + Half<Float>() * spectral::LAMBDA_RANGE);
      const auto eta = RefractionIndices::refractionEta(RefractionIndices::Vacuum, RefractionIndices::Glass);
      const auto reflectance = brdf::SpecularFresnel::dielectricInterface(One<spectral::SpectralVector>(), eta)
                                   .filmed(brdf::ThinFilm::of(index, thickness, context.wavelengths))
                                   .reflectance(One<Float4>());
      const auto white = context.fromRGB(zeroW(One<Float4>())).data;
      const auto expected = horizontalSum(white * sqr(One<Float8>() - reflectance)) / horizontalSum(white);
      Assert::IsTrue(expected < static_cast<Float>(0.75), L"the film reflects more than glass", LINE_INFO());
      Assert::AreEqual(expected, filmed / open, static_cast<Float>(2e-3), L"entry and exit", LINE_INFO());
      Assert::AreEqual(
          static_cast<Float>(0.96 * 0.96),
          floorLighting(glass(NegativeOne<Float>()), pointLightAbove()).diffuse / open, static_cast<Float>(2e-3),
          L"no film", LINE_INFO()
      );
    }

    TEST_METHOD(absorbingGlassSphereDimsAlongTheChord) {
      // absorption length 1 along the chord of length 1 (the sphere's diameter): exp(-1), with white upsampled to about
      // 1 per wavelength
      const auto lit = diffuseBelowSphere(zeroW(Float4(static_cast<Float>(1e6))), RefractionIndices::Vacuum);
      const auto absorbed = diffuseBelowSphere(zeroW(One<Float4>()), RefractionIndices::Vacuum);
      Assert::AreEqual(
          static_cast<Float>(0.3679), absorbed / lit, static_cast<Float>(0.04), L"Beer-Lambert over the chord",
          LINE_INFO()
      );
    }
    TEST_METHOD(boxLightIrradianceIsItsFormFactor) {
      // unshadowed, every shadow ray reaches the light: the exact irradiance (BoxLightFaces_test checks it)
      const auto lit = floorLighting(nothing(), squareLight(Half<Float>(), Two<Float>()));
      Assert::AreEqual(
          squareLightIrradiance(Half<Float>(), Two<Float>()), lit.diffuse, static_cast<Float>(1e-3) * lit.diffuse,
          L"irradiance", LINE_INFO()
      );
    }

    TEST_METHOD(whiteSurfaceUnderALightFillingItsHemisphereShowsTheLightsRadiance) {
      // a light of radiance 1 over the whole hemisphere of the floor point gives the irradiance pi, which a white
      // Lambert surface (diffusion / pi) reflects as radiance 1: no more light than arrives (white furnace)
      const auto lit = floorLighting(nothing(), squareLight(static_cast<Float>(1000), Two<Float>()));
      BRDFParameters parameters;
      parameters.surface.diffusion = spectral::Spectrum::constant(One<Float>());
      parameters.lighting.diffuse = spectral::Spectrum::constant(lit.diffuse);
      Assert::AreEqual(Pi<Float>(), lit.diffuse, static_cast<Float>(1e-3), L"irradiance", LINE_INFO());
      Assert::AreEqual(
          One<Float>(), x1(brdf::applyBRDF(parameters).data), static_cast<Float>(1e-3), L"reflected radiance",
          LINE_INFO()
      );
    }

    TEST_METHOD(distantBoxLightActsAsAPointLight) {
      // an area of 0.01 at a distance of 20: a point light of the intensity radiance * area
      const auto box = floorLighting(nothing(), squareLight(static_cast<Float>(0.05), static_cast<Float>(19)));
      auto point = std::make_unique<LightInfo>();
      point->position = Float4(Zero<Float>(), static_cast<Float>(19), Zero<Float>(), One<Float>());
      point->emittance = static_cast<Float>(0.01) * One<RGBS>();
      const auto pointLit = floorLighting(nothing(), std::move(point));
      Assert::AreEqual(
          pointLit.diffuse, box.diffuse, static_cast<Float>(1e-3) * pointLit.diffuse, L"far field", LINE_INFO()
      );
    }

    // squareLight with an image on its face (the one facing down: u along x, v along z), times the scale; its points
    // by the image's brightness too (spread), as the scene compiler makes them
    static std::unique_ptr<LightInfo>
    texturedSquareLight(const HDRImage &image, const Float scale, const Float halfSize, const Float height,
                        const bool spread = true) {
      auto light = squareLight(halfSize, height);
      auto texture = std::make_shared<LightSurface>();
      texture->setImage(LightInfo::faceIndex(1, false), &image, scale);
      if (spread) {
        texture->spreadByImages(*light, Zero<Float>());
      }
      light->surface = std::move(texture);
      return light;
    }

    // An image whose left half (u < 0.5) has one colour and whose right half another
    static std::unique_ptr<HDRImage> halves(const Float4 &left, const Float4 &right) {
      constexpr ASizeT Width = 256;
      auto image = std::make_unique<HDRImage>(Size2(Width, 2));
      for (ASizeT texel = 0; texel < 2 * Width; ++texel) {
        (*image)[texel] = texel % Width < Width / 2 ? left : right;
      }
      return image;
    }

    TEST_METHOD(aBoxLightWithAnEvenImageLightsAsThePlainOneTimesIt) {
      const auto grey = zeroW(Float4(static_cast<Float>(0.25)));
      const auto held = halves(grey, grey);
      const auto &image = *held;
      const auto plain = floorLighting(nothing(), squareLight(One<Float>(), Two<Float>()));
      for (const ASizeT samples : {ASizeT{16}, ASizeT{0}}) {
        const auto dimmed =
            floorLighting(nothing(), texturedSquareLight(image, One<Float>(), One<Float>(), Two<Float>()), samples);
        Assert::AreEqual(
            static_cast<Float>(0.25) * plain.diffuse, dimmed.diffuse, static_cast<Float>(1e-3) * plain.diffuse,
            L"a filter", LINE_INFO()
        );
        const auto kept = floorLighting(
            nothing(), texturedSquareLight(image, static_cast<Float>(4), One<Float>(), Two<Float>()), samples
        );
        Assert::AreEqual(
            plain.diffuse, kept.diffuse, static_cast<Float>(1e-3) * plain.diffuse, L"its mean as 1", LINE_INFO()
        );
      }
    }

    TEST_METHOD(aBoxLightWithAHalfBlackImageLightsAsItsBrightHalf) {
      // the half at x > 0 glows: a light of half the width there
      const auto held = halves(Zero<Float4>(), zeroW(One<Float4>()));
      const auto &image = *held;
      auto half = squareLight(One<Float>(), Two<Float>());
      half->position = Float4(Half<Float>(), Two<Float>(), Zero<Float>(), One<Float>());
      half->halfExtents = Float4(Half<Float>(), Zero<Float>(), One<Float>(), Zero<Float>());
      const auto expected = floorLighting(nothing(), std::move(half)).diffuse;
      const auto lit =
          floorLighting(nothing(), texturedSquareLight(image, One<Float>(), One<Float>(), Two<Float>()), 1024);
      Assert::AreEqual(expected, lit.diffuse, static_cast<Float>(0.02) * expected, L"the bright half", LINE_INFO());
      // an occluder over the bright half's side leaves the black half, which lights nothing
      const auto hidden = floorLighting(
          occluder(
              std::make_unique<Box>(), Float3(static_cast<Float>(5), static_cast<Float>(0.01), static_cast<Float>(5)),
              Float3(static_cast<Float>(5), Half<Float>(), Zero<Float>())
          ),
          texturedSquareLight(image, One<Float>(), One<Float>(), Two<Float>()), 1024
      );
      Assert::IsTrue(hidden.diffuse < static_cast<Float>(0.02) * expected, L"only the black half shows", LINE_INFO());
    }

    TEST_METHOD(aBoxLightWithAColouredImageLightsInItsColour) {
      // a red image under white light: as a red gel on the light, the light's spectrum through red's reflectance
      const auto red = Float4(One<Float>(), Zero<Float>(), Zero<Float>(), Zero<Float>());
      const auto held = halves(red, red);
      const auto &image = *held;
      auto redLight = squareLight(One<Float>(), Two<Float>());
      redLight->gel = red;
      const auto expected = floorLighting(nothing(), std::move(redLight)).diffuse;
      const auto lit =
          floorLighting(nothing(), texturedSquareLight(image, One<Float>(), One<Float>(), Two<Float>())).diffuse;
      Assert::AreEqual(expected, lit, static_cast<Float>(0.01) * expected, L"as through a red gel", LINE_INFO());
    }

    // A form light with an image on its form (by the form's texture coordinates), each value times the scale
    static std::unique_ptr<LightInfo> texturedFormLight(
        std::shared_ptr<const Form> form, const HDRImage &image, const Float4 &position, const Float3 &scale
    ) {
      auto light = formLight(std::move(form), position, scale);
      auto texture = std::make_shared<LightSurface>();
      texture->setImage(0, &image, One<Float>());
      texture->spreadByImages(*light, Zero<Float>());
      Assert::IsFalse(texture->spreadsByImages(), L"no table for a form", LINE_INFO());
      light->surface = std::move(texture);
      return light;
    }

    TEST_METHOD(formLightsWithAnEvenImageLightAsThePlainOnesTimesIt) {
      // by its outline (a sphere), its surface (a torus), its facets (a cube mesh) and a tree of them (a fine mesh)
      const auto grey = zeroW(Float4(static_cast<Float>(0.25)));
      const auto held = halves(grey, grey);
      const auto &image = *held;
      std::vector<Float2> outline;
      for (ASizeT side = 0; side < 200; ++side) {
        const auto turn = 2.0 * std::numbers::pi * static_cast<double>(side) / 200.0;
        outline.emplace_back(static_cast<Float>(std::cos(turn)), static_cast<Float>(std::sin(turn)));
      }
      const std::shared_ptr<const Form> forms[] = {
          std::make_shared<Sphere>(), std::make_shared<Torus>(static_cast<Float>(0.3)),
          std::shared_ptr<const Form>(Mesh::buildCubeMesh()),
          std::shared_ptr<const Form>(Mesh::buildLoftMesh(outline, outline))
      };
      const auto scale = Float3(static_cast<Float>(0.4));
      const auto above = Float4(static_cast<Float>(0.3), One<Float>(), static_cast<Float>(0.2), One<Float>());
      for (const auto &form : forms) {
        for (const ASizeT samples : {ASizeT{16}, ASizeT{0}}) {
          const auto plain = floorLighting(nothing(), formLight(form, above, scale), samples).diffuse;
          const auto dimmed =
              floorLighting(nothing(), texturedFormLight(form, image, above, scale), samples).diffuse;
          Assert::IsTrue(plain > Zero<Float>(), L"it lights", LINE_INFO());
          Assert::AreEqual(
              static_cast<Float>(0.25) * plain, dimmed, static_cast<Float>(1e-3) * plain,
              (std::wstring(L"times its image: form ") + std::to_wstring(&form - forms) + L", samples "
               + std::to_wstring(samples))
                  .c_str(),
              LINE_INFO()
          );
        }
      }
    }

    TEST_METHOD(aFormLightWithAHalfBlackImageLightsFromItsBrightHalf) {
      // a sphere beside the floor point, one half of its turn black: the two halves' images add up to the plain
      // light, and the point sees more of one
      const auto white = zeroW(One<Float4>());
      const auto first = halves(white, Zero<Float4>());
      const auto second = halves(Zero<Float4>(), white);
      const std::shared_ptr<const Form> sphere = std::make_shared<Sphere>();
      const auto scale = Float3(static_cast<Float>(0.4));
      const auto beside = Float4(static_cast<Float>(0.7), One<Float>(), static_cast<Float>(0.5), One<Float>());
      const auto plain = floorLighting(nothing(), formLight(sphere, beside, scale), 1024).diffuse;
      const auto one = floorLighting(nothing(), texturedFormLight(sphere, *first, beside, scale), 1024).diffuse;
      const auto other = floorLighting(nothing(), texturedFormLight(sphere, *second, beside, scale), 1024).diffuse;
      Assert::AreEqual(plain, one + other, static_cast<Float>(0.01) * plain, L"the halves add up", LINE_INFO());
      Assert::IsTrue(
          std::abs(one - other) > static_cast<Float>(0.1) * plain, L"the point sees more of one", LINE_INFO()
      );
      // the glowing sphere shows the image where a ray meets it: the two images' factors there add up to 1, each 0
      // or 1 (off the halves' border), and a ray past the sphere takes the plain light
      const auto light = texturedFormLight(sphere, *first, beside, scale);
      const auto mirrored = texturedFormLight(sphere, *second, beside, scale);
      const auto toward = normalize3(Float4(One<Float>(), static_cast<Float>(0.3), static_cast<Float>(0.2), Zero<Float>()));
      const auto onSphere = toward * Float4(static_cast<Float>(0.4));
      const auto shown = w(light->surface->factorAt(*light, onSphere, toward));
      Assert::IsTrue(shown == Zero<Float>() || shown == One<Float>(), L"a half's value", LINE_INFO());
      Assert::AreEqual(
          One<Float>(), shown + w(mirrored->surface->factorAt(*mirrored, onSphere, toward)), L"the other half's",
          LINE_INFO()
      );
      Assert::AreEqual(
          One<Float>(), w(light->surface->factorAt(*light, OneX<Float4>() * Float4(Two<Float>()), OneY<Float4>())),
          L"off the form",
          LINE_INFO()
      );
    }

    TEST_METHOD(aMeshLightWithBrightStripesPicksItsFacetsByTheImage) {
      // a cylinder mesh standing beside the floor point, its image black but for two stripes along it, an eighth
      // of its turn (wider than its facets: the weights are per facet): by the facets' form factors one of 8 points
      // finds a stripe, by their weights about half do. As a light of its facets (100 sides) and as a tree of them
      // (200): the same light, and less error with 16 shadow rays
      constexpr ASizeT Columns = 16;
      HDRImage image(Size2(Columns, 1));
      for (ASizeT texel = 0; texel < Columns; ++texel) {
        image[texel] = texel % 8 == 3 ? zeroW(Float4(static_cast<Float>(8))) : Zero<Float4>();
      }
      for (const ASizeT sides : {ASizeT{100}, ASizeT{200}}) {
        std::vector<Float2> outline;
        for (ASizeT side = 0; side < sides; ++side) {
          const auto turn = 2.0 * std::numbers::pi * static_cast<double>(side) / static_cast<double>(sides);
          outline.emplace_back(static_cast<Float>(std::cos(turn)), static_cast<Float>(std::sin(turn)));
        }
        const std::shared_ptr<const Form> mesh(Mesh::buildLoftMesh(outline, outline));
        const auto scale = Float3(static_cast<Float>(0.4));
        auto weightedError = 0.0;
        auto plainError = 0.0;
        auto mean = 0.0;
        auto plainMean = 0.0;
        constexpr int Places = 16;
        for (auto place = 0; place < Places; ++place) {
          const auto light = [&](const bool weighted) {
            // standing on the floor's level beside the point, which sees its side
            const auto position = Float4(
                static_cast<Float>(0.2) * static_cast<Float>(place % 4) + One<Float>(), static_cast<Float>(-0.4),
                static_cast<Float>(0.2) * static_cast<Float>(place / 4) - static_cast<Float>(0.3), One<Float>()
            );
            auto value = texturedFormLight(mesh, image, position, scale);
            Assert::AreEqual(
                sides > 144, std::holds_alternative<FacetTreeEmitter>(value->form->emitter), L"a tree from 576 facets on",
                LINE_INFO()
            );
            if (weighted) {
              Assert::IsTrue(weighFacetsByImage(*value, *value->surface), L"an image of contrast", LINE_INFO());
            }
            return value;
          };
          // with many shadow rays both find the same light (the facets' weights only change where the rays go)
          const auto reference = static_cast<double>(floorLighting(nothing(), light(true), 16384).diffuse);
          const auto byFormFactors = static_cast<double>(floorLighting(nothing(), light(false), 16384).diffuse);
          Assert::IsTrue(reference > 0.0, L"it lights", LINE_INFO());
          // (the form factors' points find the stripes rarely: 3 % of noise even with these many)
          Assert::AreEqual(reference, byFormFactors, 0.08 * reference, L"the same light", LINE_INFO());
          plainMean += byFormFactors / Places;
          const auto weighted = static_cast<double>(floorLighting(nothing(), light(true), 16).diffuse);
          const auto plain = static_cast<double>(floorLighting(nothing(), light(false), 16).diffuse);
          mean += reference / Places;
          weightedError += (weighted - reference) * (weighted - reference) / Places;
          plainError += (plain - reference) * (plain - reference) / Places;
        }
        Logger::WriteMessage(
            (std::to_string(sides) + " sides: weighted " + std::to_string(std::sqrt(weightedError) / mean) + ", plain "
             + std::to_string(std::sqrt(plainError) / mean) + "\n")
                .c_str()
        );
        Assert::AreEqual(mean, plainMean, 0.015 * mean, L"the same light over the places", LINE_INFO());
        // (the errors' squares 0.42 of the form factors' for the facets, 0.04 for the tree)
        Assert::IsTrue(weightedError < 0.7 * plainError, L"less error by the image's brightness", LINE_INFO());
      }

      // an even image leaves the facets without weights
      const auto grey = zeroW(Float4(static_cast<Float>(0.25)));
      const auto held = halves(grey, grey);
      auto even = texturedFormLight(
          std::shared_ptr<const Form>(Mesh::buildCubeMesh()), *held, Float4(0, 1, 0, 1), Float3(static_cast<Float>(0.4))
      );
      Assert::IsFalse(weighFacetsByImage(*even, *even->surface), L"no contrast", LINE_INFO());
      Assert::IsTrue(std::get<FacetEmitter>(even->form->emitter).weights.empty(), L"no weights", LINE_INFO());
    }

    TEST_METHOD(lightPointDensityOfATexturedBoxFaceTakesItsImagesFactor) {
      const auto held = halves(Zero<Float4>(), zeroW(Float4(static_cast<Float>(0.5))));
      const auto &image = *held;
      const auto light = texturedSquareLight(image, One<Float>(), One<Float>(), Two<Float>());
      const auto floor = floorPoint();
      const auto bright = densityAt(*light, floor, Float4(Half<Float>(), static_cast<Float>(3), Zero<Float>(), Zero<Float>()));
      const auto black = densityAt(*light, floor, Float4(-Half<Float>(), static_cast<Float>(3), Zero<Float>(), Zero<Float>()));
      Assert::IsTrue(bright.density.emits && black.density.emits, L"both on the face", LINE_INFO());
      Assert::AreEqual(Half<Float>(), bright.radiance, static_cast<Float>(1e-3), L"the image's value", LINE_INFO());
      Assert::AreEqual(Zero<Float>(), black.radiance, static_cast<Float>(1e-6), L"black", LINE_INFO());
    }

    TEST_METHOD(discAndTubeLightsWithAnEvenImageLightAsThePlainOnesTimesIt) {
      const auto grey = zeroW(Float4(static_cast<Float>(0.25)));
      const auto held = halves(grey, grey);
      const auto &image = *held;
      for (const auto kind : {ShapeLightKind::Disc, ShapeLightKind::Tube}) {
        const auto shapeLight = [kind, &image](const bool textured) {
          auto light = std::make_unique<LightInfo>();
          light->position = Float4(static_cast<Float>(0.3), One<Float>(), Zero<Float>(), One<Float>());
          light->emittance = One<RGBS>();
          ShapeLightGeometry shape{};
          shape.kind = kind;
          shape.radius = kind == ShapeLightKind::Disc ? static_cast<Float>(0.4) : static_cast<Float>(0.05);
          // a long tube: its caps, which glow plainly, add next to nothing
          shape.halfLength = static_cast<Float>(0.6);
          shape.axis = kind == ShapeLightKind::Disc ? -OneY<Float4>() : OneX<Float4>();
          shape.tangentU = OneZ<Float4>();
          shape.tangentV = cross3(shape.axis, shape.tangentU);
          light->shape = shape;
          if (textured) {
            auto texture = std::make_shared<LightSurface>();
            texture->setImage(0, &image, One<Float>());
            texture->spreadByImages(*light, Zero<Float>());
            light->surface = std::move(texture);
          }
          return light;
        };
        const auto plain = floorLighting(nothing(), shapeLight(false)).diffuse;
        for (const ASizeT samples : {ASizeT{16}, ASizeT{0}}) {
          const auto lit = floorLighting(nothing(), shapeLight(true), samples).diffuse;
          Assert::AreEqual(
              static_cast<Float>(0.25) * plain, lit, static_cast<Float>(0.01) * plain, L"a quarter", LINE_INFO()
          );
        }
      }
    }

    // The light with a glow that falls off towards its edge
    static std::unique_ptr<LightInfo> fallingOff(std::unique_ptr<LightInfo> light, const double falloff) {
      if (falloff > 0) {
        light->surface =
            std::make_shared<LightSurface>(Infinity<Float>(), Zero<Float>(), static_cast<Float>(falloff));
      }
      return light;
    }

    TEST_METHOD(aFallingOffDiscLightsAsItsIntegral) {
      // straight below a disc's middle, c the cosine to its rim: pi (1 - c^(n + 2)) for the even disc's pi (1 - c^2)
      const auto discLight = [] {
        auto light = std::make_unique<LightInfo>();
        light->position = Float4(Zero<Float>(), Zero<Float>(), Zero<Float>(), One<Float>());
        light->emittance = One<RGBS>();
        ShapeLightGeometry shape{};
        shape.kind = ShapeLightKind::Disc;
        shape.radius = One<Float>();
        shape.axis = -OneY<Float4>();
        shape.tangentU = OneX<Float4>();
        shape.tangentV = cross3(shape.axis, shape.tangentU);
        light->shape = shape;
        return light;
      };
      const auto plain = static_cast<double>(floorLighting(nothing(), discLight()).diffuse);
      for (const auto falloff : {0.5, 1.0, 2.0, 6.0}) {
        const auto cosine = std::sqrt(0.5);
        const auto expected = plain * (1.0 - std::pow(cosine, falloff + 2.0)) / (1.0 - cosine * cosine);
        const auto lit = floorLighting(nothing(), fallingOff(discLight(), falloff), 1024).diffuse;
        Assert::AreEqual(expected, static_cast<double>(lit), 0.01 * expected, L"the integral", LINE_INFO());
      }
    }

    TEST_METHOD(aFallingOffSphereLightsAsTheEvenOne) {
      // straight below a sphere the irradiance is the same whatever the falloff: what its edge loses, its middle gains
      const auto sphere = std::make_shared<Sphere>();
      const auto above = Float4(Zero<Float>(), One<Float>(), Zero<Float>(), One<Float>());
      const auto scale = Float3(static_cast<Float>(0.8));
      const auto plain = static_cast<double>(floorLighting(nothing(), formLight(sphere, above, scale), 1024).diffuse);
      for (const auto falloff : {1.0, 2.0, 4.0}) {
        const auto lit = floorLighting(nothing(), fallingOff(formLight(sphere, above, scale), falloff), 1024).diffuse;
        Assert::AreEqual(plain, static_cast<double>(lit), 0.015 * plain, L"the same light", LINE_INFO());
      }
    }

    TEST_METHOD(aFallingOffMeshLightsAsItsForm) {
      // a cylinder by its outline and a mesh of 200 sides by the tree over its facets
      std::vector<Float2> outline;
      for (ASizeT side = 0; side < 200; ++side) {
        const auto turn = 2.0 * std::numbers::pi * static_cast<double>(side) / 200.0;
        outline.emplace_back(static_cast<Float>(std::cos(turn)), static_cast<Float>(std::sin(turn)));
      }
      const auto mesh = std::shared_ptr<const Form>(Mesh::buildLoftMesh(outline, outline));
      const auto cylinder = std::make_shared<CappedCone>(One<Float>(), One<Float>());
      const auto beside = Float4(static_cast<Float>(0.8), One<Float>(), static_cast<Float>(0.2), One<Float>());
      const auto scale = Float3(static_cast<Float>(0.4));
      for (const auto falloff : {1.0, 3.0}) {
        const auto expected =
            static_cast<double>(floorLighting(nothing(), fallingOff(formLight(cylinder, beside, scale), falloff), 4096)
                                    .diffuse);
        const auto even = static_cast<double>(floorLighting(nothing(), formLight(cylinder, beside, scale)).diffuse);
        Assert::IsTrue(std::abs(expected - even) > 0.05 * even, L"the falloff counts there", LINE_INFO());
        const auto lit = floorLighting(nothing(), fallingOff(formLight(mesh, beside, scale), falloff), 4096).diffuse;
        Assert::AreEqual(expected, static_cast<double>(lit), 0.03 * expected, L"as its form", LINE_INFO());
      }
    }

    TEST_METHOD(aFallingOffLightsFirstRaysDecideWhereTheyAgree) {
      const auto beside = Float4(static_cast<Float>(0.3), One<Float>(), Zero<Float>(), One<Float>());
      const auto scale = Float3(static_cast<Float>(0.3));
      std::vector<Float2> outline;
      for (ASizeT side = 0; side < 200; ++side) {
        const auto turn = 2.0 * std::numbers::pi * static_cast<double>(side) / 200.0;
        outline.emplace_back(static_cast<Float>(std::cos(turn)), static_cast<Float>(std::sin(turn)));
      }
      const auto mesh = std::shared_ptr<const Form>(Mesh::buildLoftMesh(outline, outline));
      const std::shared_ptr<const Form> forms[] = {
          std::make_shared<Sphere>(), std::make_shared<Torus>(static_cast<Float>(0.2)), std::make_shared<Box>(), mesh
      };
      for (const auto &form : forms) {
        // (an outline's, a ring's, few facets' and a tree's samples)
        const auto falling = fallingOff(formLight(form, beside, scale), 2);
        const auto lit = [&](std::unique_ptr<SceneObject> object, const ASizeT firstRays, const UInt_32 seed,
                             ASizeT &rays) {
          return static_cast<double>(
              floorLighting(
                  std::move(object), std::make_unique<LightInfo>(*falling), 16, Half<Float>(), Zero<Float>(), 0, false,
                  nullptr, firstRays, &rays, seed
              )
                  .diffuse
          );
        };
        // seen whole: the first rays tell that they reach the light, the first block's points the falloff's mean (over
        // 200 sample patterns: a single one's 8 points scatter by a tenth)
        auto withAll = 0.0;
        auto withFirst = 0.0;
        ASizeT all{};
        ASizeT first{};
        for (UInt_32 seed = 0; seed < 200; ++seed) {
          withAll += lit(nothing(), 0, seed, all);
          withFirst += lit(nothing(), 4, seed, first);
          Assert::IsTrue(all > 8, L"all rays", LINE_INFO());
          Assert::IsTrue(first <= 4, L"the first rays", LINE_INFO());
        }
        Assert::AreEqual(withAll, withFirst, 0.02 * withAll, L"the same light on average", LINE_INFO());
        // hidden: nothing, by the first rays
        Assert::AreEqual(
            0.0, lit(sphereOccluder(static_cast<Float>(0.45)), 4, 0, first), 0.0, L"hidden", LINE_INFO()
        );
        Assert::IsTrue(first <= 4, L"hidden: the first rays", LINE_INFO());
      }
    }

    TEST_METHOD(lightPointDensityOfAFormLightTakesItsSurfacesFactor) {
      // a ring, whose points the shadow rays take on its surface: the glossy rays see its falloff and its image too
      const auto grey = zeroW(Float4(static_cast<Float>(0.25)));
      const auto held = halves(grey, grey);
      const auto ring = std::make_shared<Torus>(static_cast<Float>(0.3));
      const auto above = Float4(Zero<Float>(), One<Float>(), Zero<Float>(), One<Float>());
      const auto floor = floorPoint();
      // the ring's lowest point at the middle of its tube, straight above the floor point beside it
      auto beside = floor;
      beside.vertex = Float4(static_cast<Float>(0.7), NegativeOne<Float>(), Zero<Float>(), One<Float>());
      const auto toRing = Float4(Zero<Float>(), static_cast<Float>(1.7), Zero<Float>(), Zero<Float>());
      const auto dimmed = densityAt(*texturedFormLight(ring, *held, above, One<Float3>()), beside, toRing);
      Assert::IsTrue(dimmed.density.emits, L"on the ring", LINE_INFO());
      Assert::AreEqual(
          static_cast<Float>(0.25), dimmed.radiance, static_cast<Float>(1e-3), L"the image's value", LINE_INFO()
      );
      const auto straight = densityAt(*fallingOff(formLight(ring, above, One<Float3>()), 2), beside, toRing);
      Assert::AreEqual(Two<Float>(), straight.radiance, static_cast<Float>(0.01), L"its brightest", LINE_INFO());
    }

    TEST_METHOD(aDiscLightWithAHalfBlackImageLightsFromItsBrightHalf) {
      // a disc over the floor point, its bright half at x > 0: a board over that side hides it all
      const auto held = halves(Zero<Float4>(), zeroW(One<Float4>()));
      const auto &image = *held;
      const auto discLight = [&image](const bool textured) {
        auto light = std::make_unique<LightInfo>();
        light->position = Float4(Zero<Float>(), One<Float>(), Zero<Float>(), One<Float>());
        light->emittance = One<RGBS>();
        ShapeLightGeometry shape{};
        shape.kind = ShapeLightKind::Disc;
        shape.radius = One<Float>();
        shape.axis = -OneY<Float4>();
        shape.tangentU = OneX<Float4>();
        shape.tangentV = cross3(shape.axis, shape.tangentU);
        light->shape = shape;
        if (textured) {
          auto texture = std::make_shared<LightSurface>();
          texture->setImage(0, &image, One<Float>());
          texture->spreadByImages(*light, Zero<Float>());
          light->surface = std::move(texture);
        }
        return light;
      };
      const auto board = [](const Float side) {
        return occluder(
            std::make_unique<Box>(), Float3(static_cast<Float>(5), static_cast<Float>(0.01), static_cast<Float>(5)),
            Float3(static_cast<Float>(5) * side, Zero<Float>(), Zero<Float>())
        );
      };
      const auto plain = floorLighting(nothing(), discLight(false), 1024).diffuse;
      const auto lit = floorLighting(nothing(), discLight(true), 1024).diffuse;
      Assert::AreEqual(Half<Float>() * plain, lit, static_cast<Float>(0.02) * plain, L"half the disc", LINE_INFO());
      const auto hidden = floorLighting(board(One<Float>()), discLight(true), 1024).diffuse;
      const auto shown = floorLighting(board(NegativeOne<Float>()), discLight(true), 1024).diffuse;
      Assert::IsTrue(hidden < static_cast<Float>(0.02) * plain, L"the bright half hidden", LINE_INFO());
      Assert::AreEqual(lit, shown, static_cast<Float>(0.02) * plain, L"the black half hidden", LINE_INFO());
    }

    TEST_METHOD(boxLightCastsSoftShadows) {
      // seen from the floor point, the light of half size 1 reaches out to 18.4 degrees at its edges' centers and
      // 25.2 degrees at its corners. An occluder of radius 0.25 covers 14.5 degrees around the vertical, one of radius
      // 0.5 covers 30 degrees.
      const auto lit = floorLighting(nothing(), squareLight(One<Float>(), Two<Float>())).diffuse;
      const auto penumbra =
          floorLighting(sphereOccluder(static_cast<Float>(0.25)), squareLight(One<Float>(), Two<Float>())).diffuse;
      const auto umbra = floorLighting(sphereOccluder(Half<Float>()), squareLight(One<Float>(), Two<Float>())).diffuse;
      Assert::IsTrue(
          penumbra > static_cast<Float>(0.1) * lit && penumbra < static_cast<Float>(0.9) * lit,
          L"the light is partly hidden", LINE_INFO()
      );
      Assert::AreEqual(Zero<Float>(), umbra, static_cast<Float>(1e-6), L"the light is hidden", LINE_INFO());
    }

    TEST_METHOD(halfHiddenBoxLightIsHalfLit) {
      // a board over x < 0 (or x > 0) halfway up hides the half of the light that gives half the irradiance
      const auto board = [](const Float side) {
        return occluder(
            std::make_unique<Box>(), Float3(static_cast<Float>(5), static_cast<Float>(0.01), static_cast<Float>(5)),
            Float3(static_cast<Float>(5) * side, Half<Float>(), Zero<Float>())
        );
      };
      for (const ASizeT samples : {ASizeT{64}, ASizeT{1024}}) {
        const auto left =
            floorLighting(board(NegativeOne<Float>()), squareLight(One<Float>(), Two<Float>()), samples).diffuse;
        const auto right = floorLighting(board(One<Float>()), squareLight(One<Float>(), Two<Float>()), samples).diffuse;
        const auto lit = floorLighting(nothing(), squareLight(One<Float>(), Two<Float>()), samples).diffuse;
        Assert::AreEqual(
            lit, left + right, static_cast<Float>(1e-4) * lit, L"the same rays: the halves add up", LINE_INFO()
        );
        Assert::AreEqual(
            Half<Float>(), left / lit, samples < 1024 ? static_cast<Float>(0.05) : static_cast<Float>(0.01),
            L"half of the irradiance", LINE_INFO()
        );
      }
    }

    TEST_METHOD(boxLightWithoutSamplesCastsHardShadows) {
      // one shadow ray to the light's nearest point, which the occluder hides; without it the exact irradiance
      const auto lit = floorLighting(nothing(), squareLight(One<Float>(), Two<Float>()), 0).diffuse;
      const auto shadowed =
          floorLighting(sphereOccluder(static_cast<Float>(0.25)), squareLight(One<Float>(), Two<Float>()), 0).diffuse;
      Assert::AreEqual(
          squareLightIrradiance(One<Float>(), Two<Float>()), lit, static_cast<Float>(1e-3) * lit, L"irradiance",
          LINE_INFO()
      );
      Assert::AreEqual(Zero<Float>(), shadowed, static_cast<Float>(1e-6), L"a hard shadow", LINE_INFO());
    }

    TEST_METHOD(spotLightIrradianceIsItsFormFactor) {
      // unshadowed, every shadow ray reaches the emitter: the exact irradiance of the part seen through the shutter
      // (SpotLightPatch_test checks it), with and without samples
      for (const ASizeT samples : {ASizeT{16}, ASizeT{0}}) {
        const auto lit = floorLighting(nothing(), spotLight(Two<Float>()), samples);
        Assert::AreEqual(
            spotLightIrradiance(*spotLight(Two<Float>())), lit.diffuse, static_cast<Float>(1e-3) * lit.diffuse,
            L"irradiance", LINE_INFO()
        );
      }
    }

    TEST_METHOD(pointEmitterSpotLightsLikeAPointLightInsideItsCone) {
      // on the axis, the emitter 3.5 above the floor point: a point light there
      const auto spot = floorLighting(nothing(), spotLight(static_cast<Float>(3), Zero<Float>()));
      auto point = std::make_unique<LightInfo>();
      point->position = Float4(Zero<Float>(), static_cast<Float>(3) + Half<Float>(), Zero<Float>(), One<Float>());
      point->emittance = One<RGBS>();
      const auto pointLit = floorLighting(nothing(), std::move(point));
      Assert::AreEqual(
          pointLit.diffuse, spot.diffuse, static_cast<Float>(1e-5) * pointLit.diffuse, L"inside the cone", LINE_INFO()
      );
      Assert::AreEqual(
          pointLit.specular, spot.specular, static_cast<Float>(1e-5) * pointLit.specular, L"its highlight", LINE_INFO()
      );

      // 3 to the side, the line from the emitter crosses the shutter's plane 0.33 off the axis, beyond its 0.3
      auto aside = spotLight(static_cast<Float>(3), Zero<Float>());
      aside->position = Float4(static_cast<Float>(3), static_cast<Float>(3), Zero<Float>(), One<Float>());
      Assert::AreEqual(
          Zero<Float>(), floorLighting(nothing(), std::move(aside)).diffuse, Zero<Float>(), L"outside the cone",
          LINE_INFO()
      );
    }

    TEST_METHOD(tinyEmitterSpotLightsAsAPointEmitter) {
      // an emitter a ten-thousandth of its distance across: the point emitter's light, off the axis too (the floor
      // point 0.3 aside of it, inside the cone)
      for (const auto aside : floatArray({0.0, 0.3})) {
        auto tiny = spotLight(Two<Float>(), static_cast<Float>(1e-4));
        tiny->position = Float4(aside, Two<Float>(), Zero<Float>(), One<Float>());
        tiny->emittance = static_cast<Float>(1e8) / Pi<Float>() * One<RGBS>();
        auto point = spotLight(Two<Float>(), Zero<Float>());
        point->position = tiny->position;
        const auto tinyLit = floorLighting(nothing(), std::move(tiny)).diffuse;
        const auto pointLit = floorLighting(nothing(), std::move(point)).diffuse;
        Assert::AreEqual(
            pointLit, tinyLit, static_cast<Float>(1e-3) * pointLit, L"the point emitter's light", LINE_INFO()
        );
      }
    }

    TEST_METHOD(spotLightShadowRaysEndAtTheShutter) {
      // a sphere inside the hull, between the emitter and the shutter, doesn't shadow; one below the shutter does
      const auto inside = [] {
        return occluder(
            std::make_unique<Sphere>(), Float3(static_cast<Float>(0.1)),
            Float3(Zero<Float>(), static_cast<Float>(2.25), Zero<Float>())
        );
      };
      for (const auto emitterRadius : floatArray({0.2, 0.0})) {
        const auto lit = floorLighting(nothing(), spotLight(Two<Float>(), emitterRadius)).diffuse;
        Assert::IsTrue(lit > Zero<Float>(), L"lit", LINE_INFO());
        Assert::AreEqual(
            lit, floorLighting(inside(), spotLight(Two<Float>(), emitterRadius)).diffuse,
            static_cast<Float>(1e-6) * lit, L"inside the hull", LINE_INFO()
        );
        Assert::AreEqual(
            Zero<Float>(),
            floorLighting(sphereOccluder(static_cast<Float>(0.25)), spotLight(Two<Float>(), emitterRadius)).diffuse,
            Zero<Float>(), L"below the shutter", LINE_INFO()
        );
      }
    }

    TEST_METHOD(spotLightsShineThroughTheirOwnOpening) {
      // the opening's glowing disc lies where the shadow rays end: wherever the floor point lies in the cone (2.1 wide
      // there), it doesn't shadow it
      for (const auto emitterRadius : floatArray({0.2, 0.0})) {
        for (auto step = 0; step < 256; ++step) {
          const auto position = Float4(
              static_cast<Float>(step) / static_cast<Float>(150), Two<Float>(),
              static_cast<Float>(step % 16) / static_cast<Float>(15), One<Float>()
          );
          const auto light = [&] {
            auto spot = spotLight(Two<Float>(), emitterRadius);
            spot->position = position;
            return spot;
          };
          auto opening = occluder(std::make_unique<Disc>(), Float3(static_cast<Float>(0.3)), convert<Float3>(position));
          const auto lit = floorLighting(nothing(), light()).diffuse;
          Assert::IsTrue(lit > Zero<Float>(), L"inside the cone", LINE_INFO());
          Assert::AreEqual(lit, floorLighting(std::move(opening), light()).diffuse, static_cast<Float>(1e-6) * lit,
                           L"through its opening", LINE_INFO());
        }
      }
    }

    TEST_METHOD(spotLightsDontLightTheirOwnLuminaire) {
      // the back of the opening, in the shutter's plane, faces the emitter: lit as a surface, unlit as the spot's own
      // glowing object (its light leaves through the opening only); a point emitter's in the lanes as well
      for (const auto emitterRadius : floatArray({0.2, 0.0})) {
        Scene scene{};
        auto opening = std::make_unique<SceneObject>("opening");
        opening->setForm(std::make_unique<Sphere>());
        opening->translate(Float3(static_cast<Float>(5)));
        const auto *openingObject = opening.get();
        scene.getSceneObjects().push_back(std::move(opening));
        scene.buildSceneGraph();
        scene.getLights().push_back(spotLight(Two<Float>(), emitterRadius));
        const auto *light = scene.getLights().front().get();

        const auto context = scene.createSpectralContext(spectral::LAMBDA_MIN + Half<Float>() * spectral::LAMBDA_RANGE);
        SceneIntersection back{};
        back.vertex = light->position + light->spot->axis * static_cast<Float>(1e-6);
        back.surfaceNormal = -light->spot->axis;
        back.smoothedNormal = back.surfaceNormal;
        const auto direction =
            normalize3(Float4(static_cast<Float>(0.3), NegativeOne<Float>(), static_cast<Float>(0.2), Zero<Float>()));
        back.smoothedNdotI = Float4(dot3(back.smoothedNormal, direction));
        const Raytrace incident{
            RayCast{
                Ray{back.vertex - direction, direction}, Zero<Float4::VectorBoolType>(), Size2(0, 0),
                static_cast<Float>(100)
            },
            nullptr, 0, One<Float>(), &context
        };
        PerLightShadowCache::ShadowCacheType shadowCache(1);
        StatisticsCookie statistics{};
        const auto lit = [&] {
          return horizontalSum(scene
                                   .sampleLighting(
                                       incident, Float4(static_cast<Float>(1e-6)), Half<Float>(),
                                       brdf::SpecularFresnel(), back, 16, 0, 0, shadowCache, statistics
                                   )
                                   .diffuse.data);
        };
        back.object = openingObject;
        const auto asASurface = lit();
        dynamic_cast<SceneObject &>(*scene.getSceneObjects().front()).setLightEmitter(light);
        const auto asItsOwn = lit();
        Assert::IsTrue(asASurface > Zero<Float>(), L"another object there is lit", LINE_INFO());
        Assert::AreEqual(Zero<Float>(), asItsOwn, L"its own opening isn't", LINE_INFO());
      }
    }

    TEST_METHOD(spotLightCastsSoftShadows) {
      // from the floor point, the emitter of radius 0.2 at 3.5 covers 3.3 degrees around the vertical; a sphere of
      // radius 0.03 at the distance 1 covers 1.7 degrees
      const auto lit = floorLighting(nothing(), spotLight(Two<Float>())).diffuse;
      const auto penumbra = floorLighting(sphereOccluder(static_cast<Float>(0.03)), spotLight(Two<Float>())).diffuse;
      Assert::IsTrue(
          penumbra > static_cast<Float>(0.1) * lit && penumbra < static_cast<Float>(0.9) * lit,
          L"the emitter is partly hidden", LINE_INFO()
      );
      // without samples, the one ray to the centroid is hidden: a hard shadow
      Assert::AreEqual(
          Zero<Float>(), floorLighting(sphereOccluder(static_cast<Float>(0.03)), spotLight(Two<Float>()), 0).diffuse,
          Zero<Float>(), L"hard shadow", LINE_INFO()
      );
    }

    TEST_METHOD(honeycombDimsTheSpotLightTowardsItsCutoff) {
      // the emitter's rim lies 3.3 degrees off the vertical: a cutoff of 5 degrees passes 35 % there along the cells'
      // sides, all of it at the center, about half of the light in all
      const auto lit = floorLighting(nothing(), spotLight(Two<Float>())).diffuse;
      const auto honeycomb =
          floorLighting(
              nothing(),
              spotLight(Two<Float>(), static_cast<Float>(0.2), One<Float>() / std::tan(static_cast<Float>(0.0873)))
          )
              .diffuse;
      Assert::IsTrue(
          honeycomb > static_cast<Float>(0.3) * lit && honeycomb < static_cast<Float>(0.8) * lit, L"dimmed", LINE_INFO()
      );
      const auto wide =
          floorLighting(nothing(), spotLight(Two<Float>(), static_cast<Float>(0.2), static_cast<Float>(1e-6))).diffuse;
      Assert::AreEqual(lit, wide, static_cast<Float>(1e-4) * lit, L"a cutoff near 90 degrees passes all", LINE_INFO());
    }

    TEST_METHOD(roughSurfacesGetTheSpotLightsHighlight) {
      const auto rough =
          floorLighting(nothing(), spotLight(Two<Float>()), 16, static_cast<Float>(0.3), static_cast<Float>(0.04));
      const auto single =
          floorLighting(nothing(), spotLight(Two<Float>()), 0, static_cast<Float>(0.3), static_cast<Float>(0.04));
      Assert::IsTrue(rough.specular > Zero<Float>(), L"a rough surface gets a highlight", LINE_INFO());
      Assert::IsTrue(single.specular > Zero<Float>(), L"also without samples", LINE_INFO());
    }

    TEST_METHOD(spotLightHighlightWithGlossyRaysIsTheIntegratedBRDF) {
      // an emitter of radius 0.6 2.2 along the reflection, behind a shutter of radius 0.7 (0.23 sr): the shadow rays'
      // highlight alone, and weighed against 16 glossy rays that see the emitter through the opening plus their part,
      // integrate the BRDF over the part of the emitter seen through the shutter
      for (const auto roughness : floatArray({0.05, 0.3})) {
        constexpr ASizeT GlossyRays = 16;
        constexpr ASizeT ShadowRays = 1024;
        const auto light = [] {
          return spotLightInReflection(
              Two<Float>(), static_cast<Float>(0.6), static_cast<Float>(0.7), static_cast<Float>(0.2)
          );
        };
        const auto compensation = multipleScattering(One<Float>() / std::sqrt(static_cast<Float>(5)), roughness);
        const auto reference = spotLightHighlightReference(*light(), roughness) * compensation;
        const auto alone = floorLighting(nothing(), light(), ShadowRays, roughness, One<Float>()).specular;
        const auto shadowPart =
            floorLighting(nothing(), light(), ShadowRays, roughness, One<Float>(), GlossyRays).specular;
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
      const auto rough = floorLighting(
          nothing(), squareLight(One<Float>(), Two<Float>()), 16, static_cast<Float>(0.3), static_cast<Float>(0.04)
      );
      const auto mirror = floorLighting(
          nothing(), squareLight(One<Float>(), Two<Float>()), 16, static_cast<Float>(0.01), static_cast<Float>(0.04)
      );
      Assert::IsTrue(rough.specular > Zero<Float>(), L"a rough surface gets a highlight", LINE_INFO());
      Assert::AreEqual(
          Zero<Float>(), mirror.specular, static_cast<Float>(1e-9), L"a mirror reflects the emitter instead",
          LINE_INFO()
      );
    }

    TEST_METHOD(boxLightHighlightIsTheIntegratedBRDF) {
      // the floor point's reflection (0, 1, 2) / sqrt(5) meets the plane y = 2 at z = 6: a light of 2 x 2 there, and
      // one off to the side of the reflection. The reference integrates the GGX BRDF (F = 1) over the light's area,
      // times the compensation of the multiple scattering between the microfacets.
      const auto direction = normalize3(Float4(Zero<Float>(), NegativeOne<Float>(), Two<Float>(), Zero<Float>()));
      const auto V = -direction;
      for (const auto lightZ : floatArray({6, 0})) {
        for (const auto roughness : floatArray({0.2, 0.5})) {
          const auto light = [lightZ] {
            auto value = std::make_unique<LightInfo>();
            value->position = Float4(Zero<Float>(), Two<Float>(), lightZ, One<Float>());
            value->emittance = One<RGBS>();
            value->halfExtents = Float4(One<Float>(), Zero<Float>(), One<Float>(), Zero<Float>());
            value->emittingFaces = LightInfo::faceBit(1, false);
            return value;
          };
          const auto sampled = floorLighting(nothing(), light(), 64, roughness, One<Float>()).specular;
          const auto representative = floorLighting(nothing(), light(), 0, roughness, One<Float>()).specular;

          constexpr int Steps = 400;
          auto reference = 0.0;
          for (auto i = 0; i < Steps; ++i) {
            for (auto j = 0; j < Steps; ++j) {
              const auto toPoint = Float4(
                  NegativeOne<Float>() + (Two<Float>() * i + One<Float>()) / Steps, static_cast<Float>(3),
                  lightZ - One<Float>() + (Two<Float>() * j + One<Float>()) / Steps, Zero<Float>()
              );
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
      const auto direction = normalize3(Float4(Zero<Float>(), NegativeOne<Float>(), Two<Float>(), Zero<Float>()));
      const auto V = -direction;
      for (const auto roughness : floatArray({0.05, 0.2})) {
        const auto light = [] {
          auto value = std::make_unique<LightInfo>();
          value->position = Float4(Zero<Float>(), Two<Float>(), static_cast<Float>(6), One<Float>());
          value->emittance = One<RGBS>();
          value->halfExtents = Float4(One<Float>(), Zero<Float>(), One<Float>(), Zero<Float>());
          value->emittingFaces = LightInfo::faceBit(1, false);
          return value;
        };
        constexpr ASizeT GlossyRays = 4;
        constexpr ASizeT ShadowRays = 1024;
        const auto shadowPart =
            floorLighting(nothing(), light(), ShadowRays, roughness, One<Float>(), GlossyRays).specular;
        const auto alone = floorLighting(nothing(), light(), ShadowRays, roughness, One<Float>()).specular;
        const auto lightInfo = light();
        const auto glossy = glossyPart(*lightInfo, roughness, GlossyRays, ShadowRays, [](const Float4 &L) {
          // the plane y = 2, 3 above the floor point, within the square
          const auto distance = static_cast<Float>(3) / y(L);
          const auto hit = L * distance;
          return std::abs(x(hit)) <= One<Float>() && std::abs(z(hit) - static_cast<Float>(6)) <= One<Float>()
                     ? distance
                     : NegativeOne<Float>();
        });

        constexpr int Steps = 400;
        auto reference = 0.0;
        for (auto i = 0; i < Steps; ++i) {
          for (auto j = 0; j < Steps; ++j) {
            const auto toPoint = Float4(
                NegativeOne<Float>() + (Two<Float>() * i + One<Float>()) / Steps, static_cast<Float>(3),
                static_cast<Float>(5) + (Two<Float>() * j + One<Float>()) / Steps, Zero<Float>()
            );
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

    TEST_METHOD(aBoxLightWithAGradientLightsAsItsIntegral) {
      // the light of boxLightHighlightIsTheIntegratedBRDF with an image that rises from 0 at x = -1 to 1 at x = 1: the
      // irradiance, the highlight of the shadow rays alone, and weighed against 4 glossy rays plus their part,
      // against the integrals over its area
      constexpr ASizeT Width = 256;
      HDRImage image(Size2(Width, 2));
      for (ASizeT texel = 0; texel < 2 * Width; ++texel) {
        image[texel] = zeroW(Float4((static_cast<Float>(texel % Width) + Half<Float>()) / static_cast<Float>(Width)));
      }
      const auto direction = normalize3(Float4(Zero<Float>(), NegativeOne<Float>(), Two<Float>(), Zero<Float>()));
      const auto V = -direction;
      const auto light = [&image] {
        auto value = texturedSquareLight(image, One<Float>(), One<Float>(), Two<Float>());
        value->position = Float4(Zero<Float>(), Two<Float>(), static_cast<Float>(6), One<Float>());
        return value;
      };
      constexpr ASizeT GlossyRays = 4;
      constexpr ASizeT ShadowRays = 1024;
      for (const auto roughness : floatArray({0.1, 0.3})) {
        const auto alone = floorLighting(nothing(), light(), ShadowRays, roughness, One<Float>());
        const auto shadowPart =
            floorLighting(nothing(), light(), ShadowRays, roughness, One<Float>(), GlossyRays).specular;
        const auto lightInfo = light();
        const auto glossy = glossyPart(*lightInfo, roughness, GlossyRays, ShadowRays, [](const Float4 &L) {
          const auto distance = static_cast<Float>(3) / y(L);
          const auto hit = L * distance;
          return std::abs(x(hit)) <= One<Float>() && std::abs(z(hit) - static_cast<Float>(6)) <= One<Float>()
                     ? distance
                     : NegativeOne<Float>();
        });

        constexpr int Steps = 400;
        auto irradiance = 0.0;
        auto highlight = 0.0;
        for (auto i = 0; i < Steps; ++i) {
          for (auto j = 0; j < Steps; ++j) {
            const auto toPoint = Float4(
                NegativeOne<Float>() + (Two<Float>() * i + One<Float>()) / Steps, static_cast<Float>(3),
                static_cast<Float>(5) + (Two<Float>() * j + One<Float>()) / Steps, Zero<Float>()
            );
            const auto radiance = (2.0 * i + 1.0) / (2.0 * Steps);
            const auto distanceSquared = dot3(toPoint, toPoint);
            const auto L = toPoint / std::sqrt(distanceSquared);
            const auto NoL = y(L);
            const auto formFactor = radiance * NoL * NoL / distanceSquared;
            irradiance += formFactor;
            highlight += static_cast<double>(brdf::evaluateGGX_DG(y(V), NoL, y(normalize3(V + L)), roughness))
                         * formFactor;
          }
        }
        const auto perStep = 4.0 / (static_cast<double>(Steps) * Steps);
        const auto compensation = multipleScattering(y(V), roughness);
        irradiance *= perStep;
        highlight *= perStep * compensation;
        // the lobe leaves none of the light to the diffuse base at F0 = 1: the irradiance from a surface without one
        const auto diffuse = floorLighting(nothing(), light(), ShadowRays).diffuse;
        Assert::AreEqual(irradiance, static_cast<double>(diffuse), 0.01 * irradiance, L"irradiance", LINE_INFO());
        Assert::AreEqual(
            highlight, static_cast<double>(alone.specular), 0.03 * highlight, L"shadow rays alone", LINE_INFO()
        );
        // (of 1024 shadow rays against 4 glossy rays a part within rounding)
        Assert::IsTrue(shadowPart <= alone.specular, L"the glossy rays take a part", LINE_INFO());
        Assert::AreEqual(highlight, shadowPart + glossy * compensation, 0.03 * highlight, L"both parts", LINE_INFO());
      }
    }

    TEST_METHOD(aBoxLightWithASmallBrightSpotLightsAsItsIntegralWithLittleNoise) {
      // an image of 64 x 64 that is black but for 2 x 2 texels: by the area alone, one of 256 points finds them; with
      // the table half of the points do. The light at 16 places: the error of 16 shadow rays against the integral
      constexpr ASizeT Size = 64;
      HDRImage image(Size2(Size, Size));
      for (ASizeT texel = 0; texel < Size * Size; ++texel) {
        image[texel] = Zero<Float4>();
      }
      for (const ASizeT texel : {20 * Size + 40, 20 * Size + 41, 21 * Size + 40, 21 * Size + 41}) {
        image[texel] = zeroW(Float4(static_cast<Float>(1024)));
      }
      auto spreadError = 0.0;
      auto plainError = 0.0;
      auto mean = 0.0;
      constexpr int Places = 16;
      for (auto place = 0; place < Places; ++place) {
        const auto light = [&image, place](const bool spread) {
          auto value = texturedSquareLight(image, One<Float>(), One<Float>(), Two<Float>(), spread);
          value->position = Float4(
              static_cast<Float>(0.1) * static_cast<Float>(place % 4) - static_cast<Float>(0.15), Two<Float>(),
              static_cast<Float>(0.1) * static_cast<Float>(place / 4) - static_cast<Float>(0.15), One<Float>()
          );
          return value;
        };
        // the integral over the face: the image's factor times the form factor
        const auto held = light(false);
        constexpr int Steps = 512;
        auto reference = 0.0;
        for (auto i = 0; i < Steps; ++i) {
          for (auto j = 0; j < Steps; ++j) {
            const auto onFace = Float4(
                NegativeOne<Float>() + (Two<Float>() * i + One<Float>()) / Steps, Zero<Float>(),
                NegativeOne<Float>() + (Two<Float>() * j + One<Float>()) / Steps, Zero<Float>()
            );
            const auto factor = w(held->surface->factorAt(*held, onFace, -OneY<Float4>()));
            if (!(factor > Zero<Float>())) {
              continue;
            }
            const auto toPoint = zeroW(held->position + onFace - Float4(0, -1, 0, 1));
            const auto distanceSquared = static_cast<double>(dot3(toPoint, toPoint));
            reference += factor * static_cast<double>(y(toPoint)) * y(toPoint) / (distanceSquared * distanceSquared);
          }
        }
        reference *= 4.0 / (static_cast<double>(Steps) * Steps);
        mean += reference / Places;
        const auto exact = static_cast<double>(floorLighting(nothing(), light(true), 1024).diffuse);
        Assert::AreEqual(reference, exact, 0.02 * reference, L"the integral", LINE_INFO());
        const auto spread = static_cast<double>(floorLighting(nothing(), light(true), 16).diffuse);
        const auto plain = static_cast<double>(floorLighting(nothing(), light(false), 16).diffuse);
        spreadError += (spread - reference) * (spread - reference) / Places;
        plainError += (plain - reference) * (plain - reference) / Places;
      }
      // (0.14 of the mean for 1.0: the cells are even where the image rises and falls between its texels)
      Assert::IsTrue(std::sqrt(spreadError) < 0.2 * mean, L"by the image's brightness", LINE_INFO());
      Assert::IsTrue(std::sqrt(plainError) > 0.5 * mean, L"by the area alone", LINE_INFO());
    }

    TEST_METHOD(sphereLightHighlightIsTheIntegratedBRDF) {
      // a sphere light of radius 0.5, 3 away along the reflection: the shadow rays' highlight alone, and weighed
      // against 4 glossy rays plus their part, integrate the BRDF over the sphere's solid angle
      for (const auto roughness : floatArray({0.05, 0.3})) {
        constexpr ASizeT GlossyRays = 4;
        constexpr ASizeT ShadowRays = 1024;
        // with the multiple scattering between the microfacets compensated, at the view direction (0, 1, -2) / sqrt(5)
        const auto compensation = multipleScattering(One<Float>() / std::sqrt(static_cast<Float>(5)), roughness);
        const auto reference =
            sphereLightHighlightReference(*sphereLightInReflection(Half<Float>(), static_cast<Float>(3)), roughness)
            * compensation;
        const auto alone = floorLighting(
                               nothing(), sphereLightInReflection(Half<Float>(), static_cast<Float>(3)), ShadowRays,
                               roughness, One<Float>()
        )
                               .specular;
        const auto shadowPart = floorLighting(
                                    nothing(), sphereLightInReflection(Half<Float>(), static_cast<Float>(3)),
                                    ShadowRays, roughness, One<Float>(), GlossyRays
        )
                                    .specular;
        const auto light = sphereLightInReflection(Half<Float>(), static_cast<Float>(3));
        const auto glossy = glossyPart(*light, roughness, GlossyRays, ShadowRays, [&light](const Float4 &L) {
          return distanceToSphere(*light, L);
        });
        Assert::AreEqual(reference, static_cast<double>(alone), 0.03 * reference, L"shadow rays alone", LINE_INFO());
        Assert::AreEqual(reference, shadowPart + glossy * compensation, 0.03 * reference, L"both parts", LINE_INFO());
      }
    }

    TEST_METHOD(lightPointDensityOfABoxFaceIsPerSolidAngle) {
      // the square of 2 x 2 3 above the floor point, all above its horizon: the area density 1/4 per solid angle
      const auto light = squareLight(One<Float>(), Two<Float>());
      const auto toPoint =
          Float4(static_cast<Float>(0.3), static_cast<Float>(3), static_cast<Float>(-0.2), Zero<Float>());
      const auto distance = length3(toPoint);
      const auto [density, radiance] = densityAt(*light, floorPoint(), toPoint);
      Assert::IsTrue(density.emits, L"the face emits towards the point", LINE_INFO());
      Assert::AreEqual(
          distance * distance / (static_cast<Float>(3) / distance * static_cast<Float>(4)), density.pdf,
          static_cast<Float>(1e-4), L"density", LINE_INFO()
      );
      Assert::AreEqual(One<Float>(), radiance, static_cast<Float>(1e-3), L"the light's radiance", LINE_INFO());
    }

    TEST_METHOD(lightPointDensityOfANonEmittingFaceIsNoLight) {
      // a box of 2 x 1 x 2 whose bottom face (y = 1.5) emits: its side x = 1 seen from the floor point doesn't
      auto light = squareLight(One<Float>(), Two<Float>());
      light->halfExtents = Float4(One<Float>(), Half<Float>(), One<Float>(), Zero<Float>());
      const auto bottom =
          densityAt(
              *light, floorPoint(),
              Float4(static_cast<Float>(0.2), static_cast<Float>(2.5), static_cast<Float>(0.1), Zero<Float>())
          )
              .density;
      const auto side =
          densityAt(
              *light, floorPoint(), Float4(One<Float>(), static_cast<Float>(3), static_cast<Float>(0.2), Zero<Float>())
          )
              .density;
      Assert::IsTrue(bottom.emits && bottom.pdf > Zero<Float>(), L"the bottom face", LINE_INFO());
      Assert::IsFalse(side.emits, L"the side face", LINE_INFO());
    }

    TEST_METHOD(lightPointDensityOfASphereLightIsItsCapsDensity) {
      // above the horizon the cap's density, also where the horizon cuts the sphere (its center below the horizon);
      // a sphere entirely below the horizon has no shadow rays
      const auto floor = floorPoint();
      const auto above = sphereLightInReflection(Half<Float>(), static_cast<Float>(3));
      const auto toPoint =
          SphereLightCap(*above, floor.vertex)
              .samplePoint(Float4(static_cast<Float>(0.3), static_cast<Float>(0.6), Zero<Float>(), Zero<Float>()));
      const auto [density, radiance] = densityAt(*above, floor, toPoint);
      Assert::IsTrue(density.emits, L"the sphere emits", LINE_INFO());
      Assert::AreEqual(
          SphereLightCap(*above, floor.vertex).solidAnglePdf(toPoint), density.pdf, static_cast<Float>(1e-6),
          L"density", LINE_INFO()
      );
      Assert::AreEqual(
          One<Float>(), radiance, static_cast<Float>(1e-3), L"the intensity over the cross section", LINE_INFO()
      );

      auto cut = sphereLightInReflection(Half<Float>(), static_cast<Float>(3));
      cut->position = Float4(Zero<Float>(), static_cast<Float>(-1.2), static_cast<Float>(3), One<Float>());
      const auto onCut =
          Float4(Zero<Float>(), static_cast<Float>(-1.2), static_cast<Float>(3), One<Float>())
          + normalize3(Float4(Zero<Float>(), static_cast<Float>(0.4), NegativeOne<Float>(), Zero<Float>()))
                * Half<Float>();
      const auto cutDensity = densityAt(*cut, floor, onCut - floor.vertex).density;
      Assert::IsTrue(cutDensity.emits, L"the cut sphere emits", LINE_INFO());
      Assert::AreEqual(
          SphereLightCap(*cut, floor.vertex).solidAnglePdf(onCut - floor.vertex), cutDensity.pdf,
          static_cast<Float>(1e-6), L"and is sampled", LINE_INFO()
      );

      auto below = sphereLightInReflection(Half<Float>(), static_cast<Float>(3));
      below->position = Float4(Zero<Float>(), NegativeTwo<Float>(), static_cast<Float>(3), One<Float>());
      const auto onBelow =
          Float4(Zero<Float>(), NegativeTwo<Float>(), static_cast<Float>(3), One<Float>())
          + normalize3(Float4(Zero<Float>(), static_cast<Float>(0.4), NegativeOne<Float>(), Zero<Float>()))
                * Half<Float>();
      const auto hidden = densityAt(*below, floor, onBelow - floor.vertex).density;
      Assert::IsTrue(hidden.emits, L"the sphere below still emits", LINE_INFO());
      Assert::AreEqual(Zero<Float>(), hidden.pdf, L"but isn't sampled", LINE_INFO());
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
      Assert::AreEqual(
          toOpening * toOpening / patch.area, density.pdf, static_cast<Float>(1e-4) * density.pdf, L"density",
          LINE_INFO()
      );
      Assert::AreEqual(One<Float>(), radiance, static_cast<Float>(1e-3), L"the emitter's radiance", LINE_INFO());

      const auto [rim, rimRadiance] = densityAt(*light, floor, toCenter + spot.tangentU * static_cast<Float>(0.29));
      Assert::IsTrue(rim.emits, L"the rim is the opening's", LINE_INFO());
      Assert::AreEqual(Zero<Float>(), rim.pdf, L"not sampled", LINE_INFO());
      Assert::AreEqual(Zero<Float>(), rimRadiance, L"black", LINE_INFO());

      Assert::IsFalse(
          densityAt(*light, floor, toCenter + spot.tangentU * Half<Float>()).density.emits, L"beside the opening",
          LINE_INFO()
      );
      Assert::IsFalse(
          densityAt(*light, floor, toCenter * static_cast<Float>(0.9)).density.emits, L"in front of it", LINE_INFO()
      );

      auto honeycomb = spotLightInReflection();
      honeycomb->spot->honeycombSlope = Two<Float>();
      const auto toSide = toCenter + spot.tangentV * static_cast<Float>(0.1);
      Assert::AreEqual(
          honeycomb->spot->transmission(-normalize3(toSide)) * densityAt(*light, floor, toSide).radiance,
          densityAt(*honeycomb, floor, toSide).radiance, static_cast<Float>(1e-5), L"the honeycomb's transmission",
          LINE_INFO()
      );
    }

    TEST_METHOD(lightPointDensityOfAPointOffTheLightIsNoLight) {
      // an emitter that doesn't match its light (moved away from it) isn't the light
      const auto floor = floorPoint();
      const auto light = sphereLightInReflection(Half<Float>(), static_cast<Float>(3));
      const auto onSphere =
          SphereLightCap(*light, floor.vertex)
              .samplePoint(Float4(static_cast<Float>(0.3), static_cast<Float>(0.6), Zero<Float>(), Zero<Float>()));
      Assert::IsTrue(densityAt(*light, floor, onSphere).density.emits, L"on the sphere", LINE_INFO());
      Assert::IsFalse(
          densityAt(*light, floor, onSphere * static_cast<Float>(0.9)).density.emits, L"in front of it", LINE_INFO()
      );
    }

    TEST_METHOD(lightPointDensityIsZeroWhereTheShadowRaysDontSampleTheHighlight) {
      // below the cutoff, and seen from inside the object, sampleLighting adds no highlight of the light: the glossy
      // rays take the whole weight
      const auto floor = floorPoint();
      const auto sphere = sphereLightInReflection(Half<Float>(), static_cast<Float>(3));
      const auto onSphere =
          SphereLightCap(*sphere, floor.vertex)
              .samplePoint(Float4(static_cast<Float>(0.3), static_cast<Float>(0.6), Zero<Float>(), Zero<Float>()));
      const auto square = squareLight(One<Float>(), Two<Float>());
      const auto onSquare =
          Float4(static_cast<Float>(0.3), static_cast<Float>(3), static_cast<Float>(-0.2), Zero<Float>());
      Assert::IsTrue(densityAt(*sphere, floor, onSphere).density.pdf > Zero<Float>(), L"sampled", LINE_INFO());
      Assert::AreEqual(
          Zero<Float>(), densityAt(*sphere, floor, onSphere, static_cast<Float>(1e3)).density.pdf,
          L"sphere below the cutoff", LINE_INFO()
      );
      Assert::AreEqual(
          Zero<Float>(), densityAt(*square, floor, onSquare, static_cast<Float>(1e3)).density.pdf,
          L"box below the cutoff", LINE_INFO()
      );

      auto inside = floor;
      inside.smoothedNdotI = -floor.smoothedNdotI;
      Assert::AreEqual(
          Zero<Float>(), densityAt(*sphere, inside, onSphere).density.pdf, L"sphere from inside", LINE_INFO()
      );
      Assert::AreEqual(
          Zero<Float>(), densityAt(*square, inside, onSquare).density.pdf, L"box from inside", LINE_INFO()
      );
    }

    TEST_METHOD(sphereLightIrradianceIsExactWhereTheHorizonCutsIt) {
      // a sphere light of radiance 1 and radius 0.5 at the horizontal distance 1 from the floor point, its center 0.3,
      // 0.1, 0 and -0.2 above the horizon, and at the horizontal distance 0.6 and 0.2 above: its exact form factor
      // (Snyder 1996), with shadow rays and with one
      const auto radius = Half<Float>();
      for (const auto [horizontal, height] :
           {std::pair{One<Float>(), static_cast<Float>(0.3)}, std::pair{One<Float>(), static_cast<Float>(0.1)},
            std::pair{One<Float>(), Zero<Float>()}, std::pair{One<Float>(), static_cast<Float>(-0.2)},
            std::pair{static_cast<Float>(0.6), static_cast<Float>(0.2)}}) {
        const auto toCenter = Float4(horizontal, height, Zero<Float>(), Zero<Float>());
        const auto light = [&] {
          auto value = std::make_unique<LightInfo>();
          value->position = Float4(Zero<Float>(), NegativeOne<Float>(), Zero<Float>(), One<Float>()) + toCenter;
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
      below->position = Float4(One<Float>(), static_cast<Float>(-1.6), Zero<Float>(), One<Float>());
      below->emittance = RGBS(zeroW(Float4(Pi<Float>() * radius * radius)));
      below->radius = radius;
      Assert::AreEqual(Zero<Float>(), floorLighting(nothing(), std::move(below), 16).diffuse, L"below", LINE_INFO());
    }

    TEST_METHOD(sphereLightIrradianceIsExactAboveTheHorizon) {
      // a sphere light of radiance 1 close by (center 1.41 away, radius 0.9), entirely above the floor point's
      // horizon: the light from its center, of the intensity pi r^2 with quadratic falloff, is its exact irradiance
      const auto radius = static_cast<Float>(0.9);
      auto light = std::make_unique<LightInfo>();
      light->position = Float4(One<Float>(), Zero<Float>(), Zero<Float>(), One<Float>());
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
      const auto u = normalize3(cross3(w, OneZ<Float4>()));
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
    static std::pair<Float, Float> manyLightsLighting(
        const ASizeT pointLightSamples, const UInt_32 seeds, const int side = 5
    ) {
      // the lights' number, and how far one is along them
      const auto count = side * side;
      const auto along = static_cast<Float>(25) / static_cast<Float>(count);
      Scene scene{};
      auto aside = std::make_unique<SceneObject>("sphere aside");
      aside->setForm(std::make_unique<Sphere>());
      aside->translate(Float3(static_cast<Float>(9), Zero<Float>(), Zero<Float>()));
      scene.getSceneObjects().push_back(std::move(aside));
      scene.buildSceneGraph();
      for (auto i = 0; i < count; ++i) {
        auto light = std::make_unique<LightInfo>();
        const auto column = static_cast<Float>(i % side - side / 2);
        const auto row = static_cast<Float>(i / side - side / 2);
        const auto place = along * static_cast<Float>(i);
        light->position = Float4(column, One<Float>() + static_cast<Float>(0.1) * place, row, One<Float>());
        light->emittance = RGBS(
            static_cast<Float>(0.2) + static_cast<Float>(0.04) * place, Half<Float>(),
            static_cast<Float>(1.2) - static_cast<Float>(0.04) * place
        );
        scene.getLights().push_back(std::move(light));
      }

      const auto context = scene.createSpectralContext(spectral::LAMBDA_MIN + Half<Float>() * spectral::LAMBDA_RANGE);
      const auto floor = floorPoint();
      PerLightShadowCache::ShadowCacheType shadowCache(static_cast<ASizeT>(count));
      StatisticsCookie statistics{};
      auto diffuse = Zero<Float>();
      auto specular = Zero<Float>();
      for (auto seed = 0u; seed < seeds; ++seed) {
        const Raytrace incident{
            RayCast{
                Ray{Float4(Zero<Float>(), Zero<Float>(), NegativeTwo<Float>(), One<Float>()),
                    normalize3(Float4(Zero<Float>(), NegativeOne<Float>(), Two<Float>(), Zero<Float>()))},
                Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(100)
            },
            nullptr,
            1,
            One<Float>(),
            &context,
            seed
        };
        const auto lighting = scene.sampleLighting(
            incident, Float4(static_cast<Float>(1e-6)), Half<Float>(), opaqueLobe(static_cast<Float>(0.04)), floor, 16,
            0, pointLightSamples, shadowCache, statistics
        );
        diffuse += horizontalSum(lighting.diffuse.data) / static_cast<Float>(8);
        specular += horizontalSum(lighting.specular.data) / static_cast<Float>(8);
      }
      return {diffuse / static_cast<Float>(seeds), specular / static_cast<Float>(seeds)};
    }

  public:
    TEST_METHOD(pointLightPicksAverageToEveryLightsLighting) {
      // 4 picks among 25 lights: unbiased, the diffuse light and the highlights
      const auto [diffuse, specular] = manyLightsLighting(0, 1);
      const auto [pickedDiffuse, pickedSpecular] = manyLightsLighting(4, 4096);
      Assert::IsTrue(specular > Zero<Float>(), L"highlights", LINE_INFO());
      Assert::AreEqual(diffuse, pickedDiffuse, static_cast<Float>(0.01) * diffuse, L"diffuse", LINE_INFO());
      Assert::AreEqual(specular, pickedSpecular, static_cast<Float>(0.02) * specular, L"specular", LINE_INFO());
      // a single seed picks: its highlights differ (its diffuse light doesn't: the picks follow the unshadowed diffuse
      // light, whose estimate is exact without shadows)
      const auto [oneDiffuse, oneSpecular] = manyLightsLighting(4, 1);
      Assert::IsTrue(std::abs(oneSpecular - specular) > static_cast<Float>(1e-2) * specular, L"sampled", LINE_INFO());
      Assert::AreEqual(diffuse, oneDiffuse, static_cast<Float>(1e-4) * diffuse, L"diffuse of one seed", LINE_INFO());
    }

    TEST_METHOD(pointLightPicksAmongManyLightsGoThroughTheirTree) {
      // 16 picks among 441 lights, which have a tree (PointLightTree): unbiased, the diffuse light and the highlights;
      // a single seed's diffuse light differs too (a node counts by a bound, not by its lights' own light)
      const auto [diffuse, specular] = manyLightsLighting(0, 1, 21);
      const auto [pickedDiffuse, pickedSpecular] = manyLightsLighting(16, 4096, 21);
      Assert::IsTrue(specular > Zero<Float>(), L"highlights", LINE_INFO());
      Assert::AreEqual(diffuse, pickedDiffuse, static_cast<Float>(0.01) * diffuse, L"diffuse", LINE_INFO());
      Assert::AreEqual(specular, pickedSpecular, static_cast<Float>(0.03) * specular, L"specular", LINE_INFO());
      const auto [oneDiffuse, oneSpecular] = manyLightsLighting(16, 1, 21);
      Assert::IsTrue(std::abs(oneDiffuse - diffuse) > static_cast<Float>(1e-4) * diffuse, L"sampled", LINE_INFO());
      Assert::AreEqual(diffuse, oneDiffuse, static_cast<Float>(0.5) * diffuse, L"diffuse of one seed", LINE_INFO());
    }

    TEST_METHOD(pointLightPicksTakeEveryLightWhereThereAreNoMore) {
      const auto [diffuse, specular] = manyLightsLighting(0, 1);
      const auto [pickedDiffuse, pickedSpecular] = manyLightsLighting(25, 1);
      Assert::AreEqual(diffuse, pickedDiffuse, L"diffuse", LINE_INFO());
      Assert::AreEqual(specular, pickedSpecular, L"specular", LINE_INFO());
    }

    TEST_METHOD(aGivenLobeLightsAsTheRoughnesssOwn) {
      // the highlights come from the lobe handed in: the GGX reflection of the roughness is what the overload
      // without a lobe takes
      const auto roughness = static_cast<Float>(0.3);
      const auto F0 = static_cast<Float>(0.04);
      const auto lobe = GGXReflectionLobe(OneY<Float4>(), floorView(), roughness);
      const auto own = floorLighting(nothing(), squareLight(One<Float>(), Two<Float>()), 16, roughness, F0, 16);
      const auto given =
          floorLighting(nothing(), squareLight(One<Float>(), Two<Float>()), 16, roughness, F0, 16, false, &lobe);
      Assert::IsTrue(own.specular > Zero<Float>(), L"a highlight", LINE_INFO());
      Assert::AreEqual(own.specular, given.specular, L"specular", LINE_INFO());
      Assert::AreEqual(own.diffuse, given.diffuse, L"diffuse", LINE_INFO());
    }

    // The sky's air dims a lamp by the way to it, the blue more than the red: not within a room's size, and not a sun,
    // whose light comes from outside the air
    TEST_METHOD(theSkysAirDimsDistantLamps) {
      const auto metersPerUnit = Two<Float>();
      const auto direction = normalize3(Float4(Zero<Float>(), Half<Float>(), One<Float>(), Zero<Float>()));
      const auto litAt = [&](const Float distance, const bool air, const bool sun, spectral::SpectralVector &passed) {
        Scene scene{};
        scene.buildSceneGraph();
        if (air) {
          scene.setBackgroundShader(std::make_unique<SkyShader>(
              Half<Float>(), Zero<Float>(), static_cast<Float>(4), zeroW(Half<Float4>()), One<Float>()
          ));
        }
        auto surroundings = scene.getHeatSurroundings();
        surroundings.unitsPerMeter = One<Float>() / metersPerUnit;
        scene.setHeatSurroundings(surroundings);
        const auto floor = floorPoint();
        auto light = pointLightAt(floor.vertex + direction * Float4(distance));
        light->emittance = RGBS(Float4(distance * distance));
        if (sun) {
          light->direction = direction;
          light->emittance = One<RGBS>();
        }
        scene.getLights().push_back(std::move(light));
        const auto context =
            scene.createSpectralContext(spectral::LAMBDA_MIN + Half<Float>() * spectral::LAMBDA_RANGE);
        const auto path = sky::AirPath(
            direction, zeroW(floor.vertex + direction * Float4(static_cast<Float>(20) / metersPerUnit))
                * Float4(metersPerUnit), distance * metersPerUnit - static_cast<Float>(20)
        );
        passed = exp(-context.air.along(path, path.length()));
        const Raytrace incident{
            RayCast{
                Ray{Float4(Zero<Float>(), Zero<Float>(), NegativeTwo<Float>(), One<Float>()),
                    normalize3(Float4(Zero<Float>(), NegativeOne<Float>(), Two<Float>(), Zero<Float>()))},
                Zero<Float4::VectorBoolType>(), Size2(0, 0), static_cast<Float>(100)
            },
            nullptr, 0, One<Float>(), &context
        };
        PerLightShadowCache::ShadowCacheType shadowCache(2);
        StatisticsCookie statistics{};
        return scene.sampleLighting(
            incident, Float4(static_cast<Float>(1e-9)), Half<Float>(), opaqueLobe(Zero<Float>()), floor, 0, 0, 0,
            shadowCache, statistics
        ).diffuse.data;
      };
      const auto assertShare = [](const spectral::SpectralVector &expected, const spectral::SpectralVector &light,
                                  const spectral::SpectralVector &clear, const wchar_t *const what) {
        for (ASizeT lane = 0; lane < Float8::SIZE; ++lane) {
          Assert::AreEqual(expected[lane], light[lane] / clear[lane], static_cast<Float>(1e-3), what, LINE_INFO());
        }
      };
      spectral::SpectralVector passed;
      for (const auto distance : {static_cast<Float>(300), static_cast<Float>(3000)}) {
        const auto clear = litAt(distance, false, false, passed);
        const auto light = litAt(distance, true, false, passed);
        Assert::IsTrue(allTrue(passed < Float8(static_cast<Float>(0.99))), L"some is taken", LINE_INFO());
        assertShare(passed, light, clear, L"by the way");
      }
      const auto nearby = static_cast<Float>(8);
      const auto closeBy = litAt(nearby, true, false, passed);
      assertShare(One<spectral::SpectralVector>(), closeBy, litAt(nearby, false, false, passed), L"none in a room");
      const auto sunlight = litAt(One<Float>(), true, true, passed);
      assertShare(
          One<spectral::SpectralVector>(), sunlight, litAt(One<Float>(), false, true, passed), L"none of a sun's"
      );
    }

    TEST_METHOD(anotherLobeGivesTheHighlightsItsShape) {
      // a lobe with one value over the hemisphere (Lambert's) in place of GGX: the highlights of two point lights
      // are as their irradiances, cosine per distance squared, whatever the mirror direction. With F0 = 1 the
      // Fresnel reflectance is 1 from every direction.
      const auto roughness = static_cast<Float>(0.3);
      const auto lobe = LambertLobe(OneY<Float4>());
      const auto above = Float4(Zero<Float>(), One<Float>(), Zero<Float>(), One<Float>());
      const auto aside = Float4(Two<Float>(), Zero<Float>(), NegativeOne<Float>(), One<Float>());
      const auto fromAbove = floorLighting(nothing(), pointLightAt(above), 0, roughness, One<Float>(), 0, false, &lobe);
      const auto fromAside = floorLighting(nothing(), pointLightAt(aside), 0, roughness, One<Float>(), 0, false, &lobe);
      // the floor point is (0, -1, 0): 2 below the first light, (2, 1, -1) from the second
      const auto irradianceAbove = static_cast<Float>(1.0 / 4.0);
      const auto irradianceAside = static_cast<Float>(1.0 / (6.0 * std::sqrt(6.0)));
      Assert::IsTrue(fromAbove.specular > Zero<Float>(), L"a highlight", LINE_INFO());
      Assert::AreEqual(
          irradianceAside / irradianceAbove, fromAside.specular / fromAbove.specular, static_cast<Float>(1e-4),
          L"as the irradiances", LINE_INFO()
      );
      // GGX's own highlight is far brighter towards the mirror direction than aside
      const auto ownAbove = floorLighting(nothing(), pointLightAt(above), 0, roughness, One<Float>());
      const auto ownAside = floorLighting(nothing(), pointLightAt(aside), 0, roughness, One<Float>());
      Assert::IsTrue(
          ownAside.specular / ownAbove.specular < Half<Float>() * irradianceAside / irradianceAbove,
          L"GGX has a shape", LINE_INFO()
      );
    }
  };
}
