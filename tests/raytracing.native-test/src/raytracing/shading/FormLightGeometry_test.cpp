#include "raytracing_tests.h"

#include <raytracing/geometry/forms/CappedCone.h>
#include <raytracing/geometry/forms/CappedTorus.h>
#include <raytracing/geometry/forms/Disc.h>
#include <raytracing/geometry/forms/Goursat.h>
#include <raytracing/geometry/forms/HexagonalPrism.h>
#include <raytracing/geometry/forms/Link.h>
#include <raytracing/geometry/forms/Octahedron.h>
#include <raytracing/geometry/forms/Plane.h>
#include <raytracing/geometry/forms/QuarticSphere.h>
#include <raytracing/geometry/forms/RoundBox.h>
#include <raytracing/geometry/forms/RoundCone.h>
#include <raytracing/geometry/forms/RoundedCylinder.h>
#include <raytracing/geometry/forms/Torus.h>
#include <raytracing/geometry/forms/TriangularPrism.h>
#include <raytracing/geometry/forms/TruncatedPyramid.h>
#include <raytracing/geometry/forms/Wedge.h>
#include <raytracing/geometry/forms/meshes/Mesh.h>
#include <raytracing/shading/FormLightGeometry.h>
#include <raytracing/shading/LightInfo.h>
#include <raytracing/shading/SpotLightPatch.h>
#include <raytracing/shading/SurfaceLightView.h>
#include <raytracing/shading/sampling.h>
#include <raytracing/shading/tangent_frame.h>

#include <algorithm>
#include <cmath>
#include <numbers>

namespace raytracer::test {
  TEST_CLASS(FormLightGeometryTest) {
    // What a point sees of a form, per radiance: the irradiance from all of its surface that faces the point, also from
    // what it hides itself, and from what shows
    struct Reference {
      double facing;
      double visible;
    };

    struct View {
      Float4 point;
      Float4 normal;
    };

    // The form around (0, 2, 0), rotated and scaled like an object
    static LightInfo
    formLight(std::shared_ptr<const Form> form, const Float3 &scale, const Float3 &rotation = Zero<Float3>()) {
      LightInfo light{};
      light.position = Float4(0.0f, 2.0f, 0.0f, 1.0f);
      light.form = FormLightGeometry::of(
          std::move(form),
          vectorization::scale(
              rotate(
                  rotate(rotate(Identity<MFloat4x4>(), z(rotation), OneZ<Float4>()), y(rotation), OneY<Float4>()),
                  x(rotation), OneX<Float4>()
              ),
              scale
          )
      );
      Assert::IsTrue(light.isForm(), L"it can be a light", LINE_INFO());
      return light;
    }

    // Directions all over the cone around the form's bounds, traced through the form: it is entered at every other hit
    static Reference reference(const LightInfo &light, const View &view) {
      const auto &geometry = *light.form;
      const auto toCenter = zeroW(light.position - view.point);
      const auto distance = length3(toCenter);
      const auto bounding = geometry.form->getBounding();
      auto radius = Zero<Float>();
      for (auto corner = 0; corner < 8; ++corner) {
        radius = std::max(
            radius, length3(geometry.model * Float4(
                        corner & 1 ? x(bounding.maximum) : x(bounding.minimum),
                        corner & 2 ? y(bounding.maximum) : y(bounding.minimum),
                        corner & 4 ? z(bounding.maximum) : z(bounding.minimum), 0.0f
                    ))
        );
      }
      const auto sine = static_cast<double>(radius / distance);
      const auto versine = sine < 0.999 ? 1.0 - std::sqrt(1.0 - sine * sine) : 2.0;
      const auto frame = tangentFrame(toCenter / distance);
      const auto oneSided = geometry.convex() && geometry.convex()->oneSided;
      const auto fromCenter = zeroW(view.point - light.position);

      constexpr int Steps = 400;
      Reference sums{};
      for (auto i = 0; i < Steps; ++i) {
        const auto cosine = 1.0 - versine * (i + 0.5) / Steps;
        const auto across = std::sqrt(std::max(1.0 - cosine * cosine, 0.0));
        for (auto j = 0; j < Steps; ++j) {
          const auto turn = 2.0 * std::numbers::pi * (j + 0.5 * (i % 2)) / Steps;
          const auto direction = Float4(
              static_cast<Float>(across * std::cos(turn)), static_cast<Float>(across * std::sin(turn)),
              static_cast<Float>(cosine), 0.0f
          ) * frame;
          const auto light8 = static_cast<double>(dot3(direction, view.normal));
          if (light8 <= 0.0) {
            continue;
          }
          auto hits = 0;
          auto from = fromCenter;
          for (; hits < 8; ++hits) {
            const auto next = geometry.distance(from, direction);
            if (!(next < 1e6f) || (oneSided && hits == 1)) {
              break;
            }
            from = from + direction * Float4(next + 1e-4f);
          }
          if (oneSided && y(geometry.inverseModel * fromCenter) <= 0.0f) {
            hits = 0;
          }
          sums.facing += light8 * ((hits + 1) / 2);
          sums.visible += hits > 0 ? light8 : 0.0;
        }
      }
      const auto perDirection = 2.0 * std::numbers::pi * versine / (static_cast<double>(Steps) * Steps);
      return {sums.facing * perDirection, sums.visible * perDirection};
    }

    // Below the form, beside it, near it and far away, facing it and obliquely
    static std::vector<View> views() {
      std::vector<View> result;
      for (const auto &point : {Float4(0.0f, 0.0f, 0.0f, 1.0f), Float4(1.2f, 0.5f, -0.4f, 1.0f),
                                Float4(0.2f, 1.3f, 0.3f, 1.0f), Float4(6.0f, -3.0f, 2.0f, 1.0f)}) {
        const auto towards = normalize3(Float4(0.0f, 2.0f, 0.0f, 1.0f) - point);
        result.push_back({point, towards});
        // the horizon cuts those seen from near
        result.push_back({point, normalize3(towards + normalize3(Float4(0.9f, -0.3f, 0.7f, 0.0f)) * Float4(1.2f))});
      }
      return result;
    }

    // The light as a shape with the same size along all axes, and scaled unevenly and rotated
    static std::vector<LightInfo> placed(const std::shared_ptr<const Form> &form) {
      return {
          formLight(form, Float3(0.3f, 0.3f, 0.3f)),
          formLight(form, Float3(0.5f, 0.2f, 0.3f), Float3(-35.0f, 40.0f, 25.0f))
      };
    }

    static void assertOutlined(const std::shared_ptr<const Form> &form, const wchar_t *name) {
      for (const auto &light : placed(form)) {
        Assert::IsNotNull(light.form->convex(), name, LINE_INFO());
        for (const auto &view : views()) {
          const auto expected = reference(light, view).visible;
          const auto patch = SpotLightPatch(light, view.point, view.normal);
          Assert::AreEqual(
              expected, static_cast<double>(patch.projectedSolidAngle), 0.012 * expected + 1e-5, name, LINE_INFO()
          );
        }
      }
    }

    // A form whose points light: the irradiance without shadows, the same from the samples, the visible part from those
    // that the form doesn't hide, and the samples' density. The facets that stand for a curved surface bring that light
    // within a tolerance, and at their edges the density is that of the next one's points.
    static void assertLitBySurface(
        const std::shared_ptr<const Form> &form, const wchar_t *name, const double tolerance = 0.025,
        const double offDensityShare = 0.001
    ) {
      for (const auto &light : placed(form)) {
        Assert::IsNull(light.form->convex(), name, LINE_INFO());
        for (const auto &[point, normal] : views()) {
          const auto expected = reference(light, {point, normal});
          const SurfaceLightView view(light, point, normal);
          Assert::AreEqual(
              expected.facing, static_cast<double>(view.projectedSolidAngle), tolerance * expected.facing + 1e-5, name,
              LINE_INFO()
          );

          constexpr ASizeT Samples = 4096;
          const auto offset = sequenceOffset2D(7);
          auto facing = 0.0;
          auto visible = 0.0;
          auto offDensities = 0;
          for (ASizeT first = 0; first < Samples; first += Float8::SIZE) {
            Float8 xiX, xiY;
            sequencePoints2D(offset, first, xiX, xiY);
            const auto samples = view.sample(xiX, xiY);
            Float3 directions[Float3x8::SIZE_SOA];
            alignas(YMM_ALIGNMENT) Float distances[Float8::SIZE];
            alignas(YMM_ALIGNMENT) Float solidAngles[Float8::SIZE];
            store(samples.directions, directions);
            store(samples.distances, distances);
            store(samples.solidAngles, solidAngles);
            for (ASizeT lane = 0; lane < Float8::SIZE; ++lane) {
              if (!(solidAngles[lane] > 0.0f)) {
                continue;
              }
              const auto direction = convert<Float4>(directions[lane]);
              const auto brought = static_cast<double>(std::max(dot3(direction, normal), Zero<Float>()) * solidAngles[lane]);
              facing += brought / Samples;
              // only points that show are asked for their density, by the glossy rays that meet them
              if (light.form->glowsAt(zeroW(point - light.position), direction, distances[lane],
                                      1e-3f * distances[lane])) {
                visible += brought / Samples;
                const auto density = view.density(direction * Float4(distances[lane]));
                offDensities += std::abs(density * solidAngles[lane] - 1.0f) > 0.01f ? 1 : 0;
              }
            }
          }
          Assert::AreEqual(expected.facing, facing, tolerance * expected.facing + 1e-5, name, LINE_INFO());
          Assert::AreEqual(expected.visible, visible, 1.2 * tolerance * expected.visible + 1e-5, name, LINE_INFO());
          // but for points right at an edge, which both of its sides hold
          Assert::IsTrue(offDensities <= static_cast<int>(offDensityShare * Samples), name, LINE_INFO());
        }
      }
    }

  public:
    TEST_METHOD(convexFormsLightAsTheirOutlines) {
      assertOutlined(std::make_shared<Sphere>(), L"sphere");
      assertOutlined(std::make_shared<Disc>(), L"disc");
      assertOutlined(std::make_shared<CappedCone>(1.0f, 1.0f), L"cylinder");
      assertOutlined(std::make_shared<CappedCone>(0.6f, 0.0f), L"cone");
      assertOutlined(std::make_shared<RoundCone>(0.5f, 0.5f), L"capsule");
      assertOutlined(std::make_shared<RoundCone>(0.6f, 0.2f), L"round cone");
      assertOutlined(std::make_shared<RoundBox>(Float3(1.0f, 0.5f, 0.7f), 0.2f), L"round box");
      assertOutlined(std::make_shared<RoundedCylinder>(0.8f, 0.25f), L"rounded cylinder");
      assertOutlined(std::make_shared<QuarticSphere>(), L"quartic sphere");
    }

    TEST_METHOD(tubesLightByTheirSurface) {
      assertLitBySurface(std::make_shared<Torus>(0.2f), L"torus");
      assertLitBySurface(std::make_shared<CappedTorus>(0.15f, 2.2f), L"three quarters of a torus");
      assertLitBySurface(std::make_shared<CappedTorus>(0.15f, 0.8f), L"a quarter of a torus");
      assertLitBySurface(std::make_shared<Link>(), L"link");
    }

    TEST_METHOD(flatSidedFormsLightByTheirFacets) {
      assertLitBySurface(std::make_shared<Box>(), L"box");
      assertLitBySurface(
          std::make_shared<TruncatedPyramid>(Float2(1.0f, 0.8f), Float2(0.3f, 0.2f)), L"truncated pyramid"
      );
      assertLitBySurface(std::make_shared<HexagonalPrism>(), L"hexagonal prism");
      assertLitBySurface(std::make_shared<TriangularPrism>(), L"triangular prism");
      assertLitBySurface(std::make_shared<Wedge>(), L"wedge");
      assertLitBySurface(std::make_shared<Octahedron>(), L"octahedron");
      assertLitBySurface(std::shared_ptr<const Form>(Mesh::buildCubeMesh()), L"mesh");
    }

    TEST_METHOD(goursatSurfacesLightByFacetsBetweenTheirPoints) {
      assertLitBySurface(std::make_shared<Goursat>(0.2f), L"solid", 0.07, 0.06);
      assertLitBySurface(std::make_shared<Goursat>(), L"with holes", 0.07, 0.06);
      assertLitBySurface(std::make_shared<Goursat>(0.7f), L"eight parts", 0.07, 0.06);
    }

    // The points of the facets are on the surface, whose own distance the shadow rays end at
    TEST_METHOD(shadowRaysEndAtAGoursatSurface) {
      const auto light = formLight(std::make_shared<Goursat>(), Float3(0.3f, 0.3f, 0.3f));
      const auto point = Float4(1.2f, 0.5f, -0.4f, 1.0f);
      const SurfaceLightView view(light, point, normalize3(light.position - point));
      const auto offset = sequenceOffset2D(3);
      auto shown = 0;
      constexpr ASizeT Samples = 1024;
      for (ASizeT first = 0; first < Samples; first += Float8::SIZE) {
        Float8 xiX, xiY;
        sequencePoints2D(offset, first, xiX, xiY);
        const auto samples = view.sample(xiX, xiY);
        const auto distances = light.form->distances(zeroW(point - light.position), samples.directions);
        // the first hit of the light's own object doesn't hide the point, unless it lies on a part behind that
        shown += static_cast<int>(horizontalSum(select(
            samples.distances <= distances * Float8(1.0001f), One<Float8>(), Zero<Float8>()
        )));
      }
      Assert::IsTrue(shown > static_cast<int>(Samples * 6 / 10), L"most aren't hidden", LINE_INFO());
    }

    TEST_METHOD(aSphereIsTheExactFormFactor) {
      const auto light = formLight(std::make_shared<Sphere>(), Float3(0.3f, 0.3f, 0.3f));
      for (const auto distance : {0.35f, 1.0f, 40.0f}) {
        const auto point = Float4(0.0f, 2.0f - distance, 0.0f, 1.0f);
        const auto exact = std::numbers::pi_v<Float> * sqr(0.3f / distance);
        Assert::AreEqual(
            exact, SpotLightPatch(light, point, OneY<Float4>()).projectedSolidAngle, 0.01f * exact, L"facing it",
            LINE_INFO()
        );
      }
    }

    TEST_METHOD(aCylinderIsTheTubeLight) {
      // the tube light of radius 0.1, 1 long along x
      LightInfo tube{};
      tube.position = Float4(0.0f, 2.0f, 0.0f, 1.0f);
      ShapeLightGeometry shape{};
      shape.kind = ShapeLightKind::Tube;
      shape.axis = OneX<Float4>();
      shape.tangentU = OneZ<Float4>();
      shape.tangentV = cross3(shape.axis, shape.tangentU);
      shape.radius = 0.1f;
      shape.halfLength = 0.5f;
      tube.shape = shape;
      const auto cylinder = formLight(
          std::make_shared<CappedCone>(1.0f, 1.0f), Float3(0.1f, 0.5f, 0.1f), Float3(0.0f, 0.0f, 90.0f)
      );
      Assert::AreEqual(shape.emittingArea(), cylinder.form->emittingArea, 0.01f * shape.emittingArea(), L"area",
                       LINE_INFO());
      for (const auto &[point, normal] : views()) {
        const auto expected = SpotLightPatch(tube, point, normal).projectedSolidAngle;
        Assert::AreEqual(
            expected, SpotLightPatch(cylinder, point, normal).projectedSolidAngle, 0.01f * expected + 1e-5f,
            L"irradiance", LINE_INFO()
        );
      }
    }

    TEST_METHOD(itsAreaIsWhatLeavesTheForm) {
      const auto scale = Float3(0.5f, 0.5f, 0.5f);
      const auto pi = std::numbers::pi_v<Float>;
      Assert::AreEqual(pi, formLight(std::make_shared<Sphere>(), scale).form->emittingArea, 0.01f * pi, L"a sphere's",
                       LINE_INFO());
      Assert::AreEqual(0.25f * pi, formLight(std::make_shared<Disc>(), scale).form->emittingArea, 1e-4f,
                       L"a disc's front", LINE_INFO());
      Assert::AreEqual(6.0f, formLight(std::make_shared<Box>(), scale).form->emittingArea, 1e-3f, L"a box's",
                       LINE_INFO());
      const auto cone = pi * 0.5f * (0.5f + std::sqrt(1.25f));
      Assert::AreEqual(cone, formLight(std::make_shared<CappedCone>(1.0f, 0.0f), scale).form->emittingArea,
                       0.01f * cone, L"a cone's", LINE_INFO());

      // a torus meets a part of its own light: from far away it shows less than its area all around; the mean of what
      // it shows over all directions is a quarter of what leaves it
      const auto torus = formLight(std::make_shared<Torus>(0.3f), scale);
      const auto wholeTorus = 4.0f * pi * pi * 0.35f * 0.15f;
      Assert::IsTrue(torus.form->emittingArea < 0.95f * wholeTorus, L"a torus' hole", LINE_INFO());
      constexpr int Directions = 64;
      auto shown = 0.0;
      for (auto index = 0; index < Directions; ++index) {
        const auto height = 1.0f - (2.0f * static_cast<Float>(index) + 1.0f) / Directions;
        const auto turn = static_cast<Float>(index) * 2.399963f;
        const auto radius = std::sqrt(1.0f - height * height);
        const auto direction = Float4(radius * std::cos(turn), height, radius * std::sin(turn), 0.0f);
        const auto seen = reference(torus, {torus.position + direction * Float4(50.0f), -direction});
        shown += 4.0 * 2500.0 * seen.visible / Directions;
      }
      Assert::AreEqual(shown, static_cast<double>(torus.form->emittingArea), 0.02 * shown, L"a torus'", LINE_INFO());
    }

    // Goursat's surface of the hollowness 0 is the quartic sphere, whose area its outlines give
    TEST_METHOD(aGoursatSurfacesAreaIsWhatItShows) {
      for (const auto &scale : {Float3(0.3f, 0.3f, 0.3f), Float3(0.5f, 0.1f, 0.3f)}) {
        const auto expected = formLight(std::make_shared<QuarticSphere>(), scale).form->emittingArea;
        Assert::AreEqual(expected, formLight(std::make_shared<Goursat>(0.0f), scale).form->emittingArea,
                         0.02f * expected, L"area", LINE_INFO());
      }
    }

    TEST_METHOD(itGlowsWhereARayMeetsItsSurface) {
      const auto torus = formLight(std::make_shared<Torus>(0.2f), Float3(0.5f, 0.5f, 0.5f));
      const auto &form = *torus.form;
      // from 2 below: the tube around a circle of radius 0.4, 0.1 thick; its hole
      const auto below = Float4(0.4f, -2.0f, 0.0f, 0.0f);
      Assert::AreEqual(1.9f, form.distance(below, OneY<Float4>()), 1e-4f, L"its tube", LINE_INFO());
      Assert::IsTrue(form.glowsAt(below, OneY<Float4>(), 1.9f, 1e-3f), L"there", LINE_INFO());
      Assert::IsFalse(form.glowsAt(below, OneY<Float4>(), 2.1f, 1e-3f), L"not on its other side", LINE_INFO());
      Assert::IsFalse(form.glowsAt(Float4(0.0f, -2.0f, 0.0f, 0.0f), OneY<Float4>(), 2.0f, 1e-3f), L"nor in its hole",
                      LINE_INFO());
      const auto disc = formLight(std::make_shared<Disc>(), Float3(0.5f, 0.5f, 0.5f));
      const auto above = Float4(0.1f, 1.0f, 0.1f, 0.0f);
      Assert::IsTrue(disc.form->glowsAt(above, -OneY<Float4>(), 1.0f, 1e-3f), L"a disc's front", LINE_INFO());
      Assert::IsFalse(disc.form->glowsAt(-above, OneY<Float4>(), 1.0f, 1e-3f), L"not its back", LINE_INFO());
    }

    TEST_METHOD(itLightsNothingInsideAndBehind) {
      const auto sphere = formLight(std::make_shared<Sphere>(), Float3(0.3f, 0.3f, 0.3f));
      Assert::AreEqual(
          0.0f, SpotLightPatch(sphere, Float4(0.1f, 2.0f, 0.0f, 1.0f), OneY<Float4>()).totalArea, L"inside", LINE_INFO()
      );
      Assert::AreEqual(
          0.0f, SpotLightPatch(sphere, Float4(0.0f, 3.0f, 0.0f, 1.0f), OneY<Float4>()).totalArea, L"below the horizon",
          LINE_INFO()
      );
      const auto disc = formLight(std::make_shared<Disc>(), Float3(0.3f, 0.3f, 0.3f));
      Assert::AreEqual(
          0.0f, SpotLightPatch(disc, Float4(0.0f, 1.0f, 0.0f, 1.0f), OneY<Float4>()).totalArea, L"behind a disc",
          LINE_INFO()
      );
    }

    TEST_METHOD(aPlaneIsNoLight) {
      Assert::IsFalse(FormLightGeometry::of(std::make_shared<Plane>(), Identity<MFloat4x4>()).has_value(), L"a plane",
                      LINE_INFO());
      Assert::IsFalse(FormLightGeometry::of(nullptr, Identity<MFloat4x4>()).has_value(), L"no form", LINE_INFO());
    }
  };
}
