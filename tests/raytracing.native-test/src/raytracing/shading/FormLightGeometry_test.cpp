#include "raytracing_tests.h"
#include "facet_checks.h"

#include <raytracing/common/float_array.h>
#include <raytracing/geometry/forms/CappedCone.h>
#include <raytracing/geometry/forms/CappedTorus.h>
#include <raytracing/geometry/forms/Disc.h>
#include <raytracing/geometry/forms/Goursat.h>
#include <raytracing/geometry/forms/Lathe.h>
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
#include <raytracing/geometry/forms/csg/CSGLayer.h>
#include <raytracing/geometry/forms/csg/CSGNode.h>
#include <raytracing/geometry/forms/meshes/Mesh.h>
#include <raytracing/shading/FacetEmitter.h>
#include <raytracing/shading/FormLightGeometry.h>
#include <raytracing/shading/LightInfo.h>
#include <raytracing/shading/SpotLightPatch.h>
#include <raytracing/shading/SurfaceLightView.h>
#include <raytracing/shading/sampling.h>
#include <raytracing/shading/tangent_frame.h>

#include <algorithm>
#include <cmath>
#include <memory>
#include <numbers>
#include <utility>
#include <vector>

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
      light.position = Float4(Zero<Float>(), Two<Float>(), Zero<Float>(), One<Float>());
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

    // Directions all over the cone around the form's bounds, traced through the form: a solid is entered once per
    // span of the ray inside it (stepping on from hit to hit would step over a thin rim's second one and count the rim
    // twice), a form that isn't one at every other hit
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
                        corner & 4 ? z(bounding.maximum) : z(bounding.minimum), Zero<Float>()
                    ))
        );
      }
      const auto sine = static_cast<double>(radius / distance);
      const auto versine = sine < 0.999 ? 1.0 - std::sqrt(1.0 - sine * sine) : 2.0;
      const auto frame = tangentFrame(toCenter / distance);
      const auto oneSided = geometry.convex() && geometry.convex()->oneSided;
      const auto fromCenter = zeroW(view.point - light.position);
      const auto solid = geometry.form->isSolid();
      const auto origin = geometry.inverseModel * fromCenter;

      constexpr int Steps = 400;
      Reference sums{};
      for (auto i = 0; i < Steps; ++i) {
        const auto cosine = 1.0 - versine * (i + 0.5) / Steps;
        const auto across = std::sqrt(std::max(1.0 - cosine * cosine, 0.0));
        for (auto j = 0; j < Steps; ++j) {
          const auto turn = 2.0 * std::numbers::pi * (j + 0.5 * (i % 2)) / Steps;
          const auto direction = Float4(
              static_cast<Float>(across * std::cos(turn)), static_cast<Float>(across * std::sin(turn)),
              static_cast<Float>(cosine), Zero<Float>()
          ) * frame;
          const auto light8 = static_cast<double>(dot3(direction, view.normal));
          if (light8 <= 0.0) {
            continue;
          }
          auto hits = 0;
          auto from = fromCenter;
          if (solid) {
            SpanList spans;
            geometry.form->findSpans(lineFrom(origin, geometry.inverseModel * direction), spans);
            for (const auto &span : spans) {
              hits += span.exit.distance > Zero<Float>() ? 2 : 0;
            }
          }
          for (; !solid && hits < 8; ++hits) {
            const auto next = geometry.distance(from, direction);
            if (!(next < static_cast<Float>(1e6)) || (oneSided && hits == 1)) {
              break;
            }
            from = from + direction * Float4(next + static_cast<Float>(1e-4));
          }
          if (oneSided && y(geometry.inverseModel * fromCenter) <= Zero<Float>()) {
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
      for (const auto &point :
           {OneW<Float4>(), Float4(static_cast<Float>(1.2), Half<Float>(), static_cast<Float>(-0.4), One<Float>()),
            Float4(static_cast<Float>(0.2), static_cast<Float>(1.3), static_cast<Float>(0.3), One<Float>()),
            Float4(static_cast<Float>(6), static_cast<Float>(-3), Two<Float>(), One<Float>())}) {
        const auto towards = normalize3(Float4(Zero<Float>(), Two<Float>(), Zero<Float>(), One<Float>()) - point);
        result.push_back({point, towards});
        // the horizon cuts those seen from near
        result.push_back(
            {point, normalize3(
                        towards
                        + normalize3(Float4(
                              static_cast<Float>(0.9), static_cast<Float>(-0.3), static_cast<Float>(0.7), Zero<Float>()
                          )) * Float4(static_cast<Float>(1.2))
                    )}
        );
      }
      return result;
    }

    // The light as a shape with the same size along all axes, and scaled unevenly and rotated
    static std::vector<LightInfo> placed(const std::shared_ptr<const Form> &form) {
      return {
          formLight(form, Float3(static_cast<Float>(0.3))),
          formLight(
              form, Float3(Half<Float>(), static_cast<Float>(0.2), static_cast<Float>(0.3)),
              Float3(static_cast<Float>(-35), static_cast<Float>(40), static_cast<Float>(25))
          )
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
              if (!(solidAngles[lane] > Zero<Float>())) {
                continue;
              }
              const auto direction = convert<Float4>(directions[lane]);
              const auto brought = static_cast<double>(std::max(dot3(direction, normal), Zero<Float>()) * solidAngles[lane]);
              facing += brought / Samples;
              // only points that show are asked for their density, by the glossy rays that meet them
              if (light.form->glowsAt(zeroW(point - light.position), direction, distances[lane],
                                      static_cast<Float>(1e-3) * distances[lane])) {
                visible += brought / Samples;
                const auto density = view.density(direction * Float4(distances[lane]));
                offDensities += std::abs(density * solidAngles[lane] - One<Float>()) > static_cast<Float>(0.01) ? 1 : 0;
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
      assertOutlined(std::make_shared<CappedCone>(One<Float>(), One<Float>()), L"cylinder");
      assertOutlined(std::make_shared<CappedCone>(static_cast<Float>(0.6), Zero<Float>()), L"cone");
      assertOutlined(std::make_shared<RoundCone>(Half<Float>(), Half<Float>()), L"capsule");
      assertOutlined(std::make_shared<RoundCone>(static_cast<Float>(0.6), static_cast<Float>(0.2)), L"round cone");
      assertOutlined(
          std::make_shared<RoundBox>(
              Float3(One<Float>(), Half<Float>(), static_cast<Float>(0.7)), static_cast<Float>(0.2)
          ),
          L"round box"
      );
      assertOutlined(
          std::make_shared<RoundedCylinder>(static_cast<Float>(0.8), static_cast<Float>(0.25)), L"rounded cylinder"
      );
      assertOutlined(std::make_shared<QuarticSphere>(), L"quartic sphere");
    }

    TEST_METHOD(tubesLightByTheirSurface) {
      assertLitBySurface(std::make_shared<Torus>(static_cast<Float>(0.2)), L"torus");
      assertLitBySurface(
          std::make_shared<CappedTorus>(static_cast<Float>(0.15), static_cast<Float>(2.2)), L"three quarters of a torus"
      );
      assertLitBySurface(
          std::make_shared<CappedTorus>(static_cast<Float>(0.15), static_cast<Float>(0.8)), L"a quarter of a torus"
      );
      assertLitBySurface(std::make_shared<Link>(), L"link");
    }

    TEST_METHOD(flatSidedFormsLightByTheirFacets) {
      assertLitBySurface(std::make_shared<Box>(), L"box");
      assertLitBySurface(
          std::make_shared<TruncatedPyramid>(
              Float2(One<Float>(), static_cast<Float>(0.8)), Float2(static_cast<Float>(0.3), static_cast<Float>(0.2))
          ),
          L"truncated pyramid"
      );
      assertLitBySurface(std::make_shared<HexagonalPrism>(), L"hexagonal prism");
      assertLitBySurface(std::make_shared<TriangularPrism>(), L"triangular prism");
      assertLitBySurface(std::make_shared<Wedge>(), L"wedge");
      assertLitBySurface(std::make_shared<Octahedron>(), L"octahedron");
      assertLitBySurface(std::shared_ptr<const Form>(Mesh::buildCubeMesh()), L"mesh");
    }

    TEST_METHOD(goursatSurfacesLightByFacetsBetweenTheirPoints) {
      assertLitBySurface(std::make_shared<Goursat>(static_cast<Float>(0.2)), L"solid", 0.07, 0.06);
      assertLitBySurface(std::make_shared<Goursat>(), L"with holes", 0.07, 0.06);
      assertLitBySurface(std::make_shared<Goursat>(static_cast<Float>(0.7)), L"eight parts", 0.07, 0.06);
    }

    // A vase that holds a hollow (whose inside lights the point through its mouth), a barrel closed by level caps
    TEST_METHOD(lathesLightByFacetsBetweenTheirPoints) {
      std::vector<Float2> vase;
      for (const auto &[radius, height] :
           {std::pair{0.0, -1.0}, {0.5, -1.0}, {0.6, -0.6}, {0.8, 0.0}, {0.5, 0.6}, {0.3, 0.8}, {0.35, 1.0},
            {0.3, 1.0}, {0.25, 0.8}, {0.45, 0.6}, {0.7, 0.0}, {0.5, -0.6}, {0.4, -0.9}, {0.0, -0.9}}) {
        vase.emplace_back(static_cast<Float>(radius), static_cast<Float>(height));
      }
      assertLitBySurface(std::make_shared<Lathe>(vase), L"vase", 0.07, 0.06);
      assertLitBySurface(
          std::make_shared<Lathe>(std::vector{
              Float2(Half<Float>(), NegativeOne<Float>()), Float2(One<Float>(), Zero<Float>()),
              Float2(Half<Float>(), One<Float>())
          }),
          L"barrel", 0.07, 0.06
      );
    }

    static TransformInfo placed(const Float3 &translation, const Float3 &scale) {
      TransformInfo transform;
      transform.translation = translation;
      transform.scale = scale;
      return transform;
    }

    static CSGOperand ball(const Float3 &translation, const Float scale) {
      return CSGOperand(std::make_unique<Sphere>(), placed(translation, Float3(scale)));
    }

    // The parts of their operands' facets on their surface, cut where the operands cross
    TEST_METHOD(csgFormsLightByTheirOperandsFacets) {
      const auto crater = Float3(static_cast<Float>(0.7), static_cast<Float>(0.3), static_cast<Float>(0.4));
      assertLitBySurface(
          std::make_shared<CSGNode>(
              CSGOperation::Difference, ball(Zero<Float3>(), One<Float>()), ball(crater, static_cast<Float>(0.6))
          ),
          L"a sphere with a crater", 0.05, 0.06
      );
      const auto apart = Float3(static_cast<Float>(1.6), Zero<Float>(), Zero<Float>());
      assertLitBySurface(
          std::make_shared<CSGNode>(
              CSGOperation::Intersection, ball(Zero<Float3>(), One<Float>()), ball(apart, One<Float>())
          ),
          L"a lens", 0.05, 0.06
      );
      assertLitBySurface(
          std::make_shared<CSGNode>(
              CSGOperation::Intersection, ball(Zero<Float3>(), One<Float>()),
              CSGOperand(std::make_unique<Box>(), placed(Zero<Float3>(), Float3(static_cast<Float>(0.75))))
          ),
          L"a sphere in a box", 0.05, 0.06
      );
      assertLitBySurface(
          std::make_shared<CSGNode>(
              CSGOperation::Difference, CSGOperand(std::make_unique<Box>()),
              CSGOperand(
                  std::make_unique<CappedCone>(One<Float>(), One<Float>()),
                  placed(Zero<Float3>(), Float3(Half<Float>(), static_cast<Float>(1.5), Half<Float>()))
              )
          ),
          L"a box with a hole", 0.05, 0.06
      );
      std::vector<CSGLayerOperand> operands;
      operands.emplace_back(
          std::make_unique<Box>(), placed(Zero<Float3>(), Float3(1, static_cast<Float>(0.25), 1)), false
      );
      operands.emplace_back(
          std::make_unique<Sphere>(),
          placed(Float3(Half<Float>(), static_cast<Float>(0.25), Half<Float>()), Float3(Half<Float>())), false
      );
      operands.emplace_back(
          std::make_unique<Sphere>(),
          placed(Float3(-Half<Float>(), static_cast<Float>(0.25), -Half<Float>()), Float3(Half<Float>())), true
      );
      assertLitBySurface(std::make_shared<CSGLayer>(std::move(operands)), L"a plate", 0.05, 0.06);
    }

    // Flat operands leave flat facets: nothing to move the rays' ends to, no area to scale
    TEST_METHOD(aCSGFormOfFlatOperandsLightsAsAFlatSidedForm) {
      const auto notched = std::make_shared<CSGNode>(
          CSGOperation::Difference, CSGOperand(std::make_unique<Box>()),
          CSGOperand(std::make_unique<Box>(), placed(Float3(Half<Float>()), Float3(static_cast<Float>(0.6))))
      );
      const auto emitter = FacetEmitter::of(*notched, Identity<MFloat4x4>());
      Assert::IsTrue(emitter.has_value(), L"an emitter", LINE_INFO());
      Assert::AreEqual(Zero<Float>(), emitter->depth, L"depth", LINE_INFO());
      Assert::AreEqual(One<Float>(), emitter->areaScale, L"area scale", LINE_INFO());
      // the box's faces, the notch's three instead of the corner's
      Assert::AreEqual(static_cast<Float>(24), emitter->area(), static_cast<Float>(1e-3), L"area", LINE_INFO());
      assertLitBySurface(notched, L"a notched box");
    }

    // An infinite form has no facets, as a layer of more operands than csgFacets takes
    TEST_METHOD(aCSGFormWithoutFacetsIsNoLight) {
      const auto slab = std::make_shared<CSGNode>(
          CSGOperation::Union, CSGOperand(std::make_unique<Box>()), CSGOperand(std::make_unique<Plane>())
      );
      Assert::IsFalse(FormLightGeometry::of(slab, Identity<MFloat4x4>()).has_value(), L"infinite", LINE_INFO());
    }

    // A lathe of a straight side turned is the cylinder, whose area its outline gives
    TEST_METHOD(aLathesAreaIsWhatItShows) {
      for (const auto &scale :
           {Float3(static_cast<Float>(0.3)), Float3(Half<Float>(), static_cast<Float>(0.1), static_cast<Float>(0.3))}) {
        const auto expected =
            formLight(std::make_shared<CappedCone>(One<Float>(), One<Float>()), scale).form->emittingArea;
        const auto lathe =
            std::make_shared<Lathe>(std::vector{Float2(One<Float>(), NegativeOne<Float>()), One<Float2>()});
        Assert::AreEqual(expected, formLight(lathe, scale).form->emittingArea, static_cast<Float>(0.02) * expected,
                         L"area", LINE_INFO());
      }
    }

    // The points of the facets are on the surface, whose own distance the shadow rays end at
    TEST_METHOD(shadowRaysEndAtAGoursatSurface) {
      const auto light = formLight(std::make_shared<Goursat>(), Float3(static_cast<Float>(0.3)));
      const auto point = Float4(static_cast<Float>(1.2), Half<Float>(), static_cast<Float>(-0.4), One<Float>());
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
            samples.distances <= distances * Float8(static_cast<Float>(1.0001)), One<Float8>(), Zero<Float8>()
        )));
      }
      Assert::IsTrue(shown > static_cast<int>(Samples * 6 / 10), L"most aren't hidden", LINE_INFO());
    }

    TEST_METHOD(aSphereIsTheExactFormFactor) {
      const auto light = formLight(std::make_shared<Sphere>(), Float3(static_cast<Float>(0.3)));
      for (const auto distance : floatArray({0.35, 1.0, 40.0})) {
        const auto point = Float4(Zero<Float>(), Two<Float>() - distance, Zero<Float>(), One<Float>());
        const auto exact = std::numbers::pi_v<Float> * sqr(static_cast<Float>(0.3) / distance);
        Assert::AreEqual(
            exact, SpotLightPatch(light, point, OneY<Float4>()).projectedSolidAngle, static_cast<Float>(0.01) * exact,
            L"facing it", LINE_INFO()
        );
      }
    }

    TEST_METHOD(aCylinderIsTheTubeLight) {
      // the tube light of radius 0.1, 1 long along x
      LightInfo tube{};
      tube.position = Float4(Zero<Float>(), Two<Float>(), Zero<Float>(), One<Float>());
      ShapeLightGeometry shape{};
      shape.kind = ShapeLightKind::Tube;
      shape.axis = OneX<Float4>();
      shape.tangentU = OneZ<Float4>();
      shape.tangentV = cross3(shape.axis, shape.tangentU);
      shape.radius = static_cast<Float>(0.1);
      shape.halfLength = Half<Float>();
      tube.shape = shape;
      const auto cylinder = formLight(
          std::make_shared<CappedCone>(One<Float>(), One<Float>()),
          Float3(static_cast<Float>(0.1), Half<Float>(), static_cast<Float>(0.1)),
          Float3(Zero<Float>(), Zero<Float>(), static_cast<Float>(90))
      );
      Assert::AreEqual(
          shape.emittingArea(), cylinder.form->emittingArea, static_cast<Float>(0.01) * shape.emittingArea(), L"area",
          LINE_INFO()
      );
      for (const auto &[point, normal] : views()) {
        const auto expected = SpotLightPatch(tube, point, normal).projectedSolidAngle;
        Assert::AreEqual(
            expected, SpotLightPatch(cylinder, point, normal).projectedSolidAngle,
            static_cast<Float>(0.01) * expected + static_cast<Float>(1e-5), L"irradiance", LINE_INFO()
        );
      }
    }

    TEST_METHOD(itsAreaIsWhatLeavesTheForm) {
      const auto scale = Half<Float3>();
      const auto pi = std::numbers::pi_v<Float>;
      Assert::AreEqual(
          pi, formLight(std::make_shared<Sphere>(), scale).form->emittingArea, static_cast<Float>(0.01) * pi,
          L"a sphere's", LINE_INFO()
      );
      Assert::AreEqual(
          static_cast<Float>(0.25) * pi, formLight(std::make_shared<Disc>(), scale).form->emittingArea,
          static_cast<Float>(1e-4), L"a disc's front", LINE_INFO()
      );
      Assert::AreEqual(
          static_cast<Float>(6), formLight(std::make_shared<Box>(), scale).form->emittingArea, static_cast<Float>(1e-3),
          L"a box's", LINE_INFO()
      );
      const auto cone = pi * Half<Float>() * (Half<Float>() + std::sqrt(static_cast<Float>(1.25)));
      Assert::AreEqual(
          cone, formLight(std::make_shared<CappedCone>(One<Float>(), Zero<Float>()), scale).form->emittingArea,
          static_cast<Float>(0.01) * cone, L"a cone's", LINE_INFO()
      );

      // a torus meets a part of its own light: from far away it shows less than its area all around; the mean of what
      // it shows over all directions is a quarter of what leaves it
      const auto torus = formLight(std::make_shared<Torus>(static_cast<Float>(0.3)), scale);
      const auto wholeTorus = static_cast<Float>(4) * pi * pi * static_cast<Float>(0.35) * static_cast<Float>(0.15);
      Assert::IsTrue(torus.form->emittingArea < static_cast<Float>(0.95) * wholeTorus, L"a torus' hole", LINE_INFO());
      constexpr int Directions = 64;
      auto shown = 0.0;
      for (auto index = 0; index < Directions; ++index) {
        const auto height = One<Float>() - (Two<Float>() * static_cast<Float>(index) + One<Float>()) / Directions;
        const auto turn = static_cast<Float>(index) * static_cast<Float>(2.399963);
        const auto radius = std::sqrt(One<Float>() - height * height);
        const auto direction = Float4(radius * std::cos(turn), height, radius * std::sin(turn), Zero<Float>());
        const auto seen = reference(torus, {torus.position + direction * Float4(static_cast<Float>(50)), -direction});
        shown += 4.0 * 2500.0 * seen.visible / Directions;
      }
      Assert::AreEqual(shown, static_cast<double>(torus.form->emittingArea), 0.02 * shown, L"a torus'", LINE_INFO());
    }

    // Goursat's surface of the hollowness 0 is the quartic sphere, whose area its outlines give
    TEST_METHOD(aGoursatSurfacesAreaIsWhatItShows) {
      for (const auto &scale :
           {Float3(static_cast<Float>(0.3)), Float3(Half<Float>(), static_cast<Float>(0.1), static_cast<Float>(0.3))}) {
        const auto expected = formLight(std::make_shared<QuarticSphere>(), scale).form->emittingArea;
        Assert::AreEqual(expected, formLight(std::make_shared<Goursat>(Zero<Float>()), scale).form->emittingArea,
                         static_cast<Float>(0.02) * expected, L"area", LINE_INFO());
      }
    }

    TEST_METHOD(itGlowsWhereARayMeetsItsSurface) {
      const auto torus = formLight(std::make_shared<Torus>(static_cast<Float>(0.2)), Half<Float3>());
      const auto &form = *torus.form;
      // from 2 below: the tube around a circle of radius 0.4, 0.1 thick; its hole
      const auto below = Float4(static_cast<Float>(0.4), NegativeTwo<Float>(), Zero<Float>(), Zero<Float>());
      Assert::AreEqual(
          static_cast<Float>(1.9), form.distance(below, OneY<Float4>()), static_cast<Float>(1e-4), L"its tube",
          LINE_INFO()
      );
      Assert::IsTrue(
          form.glowsAt(below, OneY<Float4>(), static_cast<Float>(1.9), static_cast<Float>(1e-3)), L"there", LINE_INFO()
      );
      Assert::IsFalse(
          form.glowsAt(below, OneY<Float4>(), static_cast<Float>(2.1), static_cast<Float>(1e-3)),
          L"not on its other side", LINE_INFO()
      );
      Assert::IsFalse(
          form.glowsAt(
              Float4(Zero<Float>(), NegativeTwo<Float>(), Zero<Float>(), Zero<Float>()), OneY<Float4>(), Two<Float>(),
              static_cast<Float>(1e-3)
          ),
          L"nor in its hole", LINE_INFO()
      );
      const auto disc = formLight(std::make_shared<Disc>(), Half<Float3>());
      const auto above = Float4(static_cast<Float>(0.1), One<Float>(), static_cast<Float>(0.1), Zero<Float>());
      Assert::IsTrue(
          disc.form->glowsAt(above, -OneY<Float4>(), One<Float>(), static_cast<Float>(1e-3)), L"a disc's front",
          LINE_INFO()
      );
      Assert::IsFalse(
          disc.form->glowsAt(-above, OneY<Float4>(), One<Float>(), static_cast<Float>(1e-3)), L"not its back",
          LINE_INFO()
      );
    }

    TEST_METHOD(itLightsNothingInsideAndBehind) {
      const auto sphere = formLight(std::make_shared<Sphere>(), Float3(static_cast<Float>(0.3)));
      Assert::AreEqual(
          Zero<Float>(),
          SpotLightPatch(
              sphere, Float4(static_cast<Float>(0.1), Two<Float>(), Zero<Float>(), One<Float>()), OneY<Float4>()
          )
              .totalArea,
          L"inside", LINE_INFO()
      );
      Assert::AreEqual(
          Zero<Float>(),
          SpotLightPatch(
              sphere, Float4(Zero<Float>(), static_cast<Float>(3), Zero<Float>(), One<Float>()), OneY<Float4>()
          )
              .totalArea,
          L"below the horizon", LINE_INFO()
      );
      const auto disc = formLight(std::make_shared<Disc>(), Float3(static_cast<Float>(0.3)));
      Assert::AreEqual(
          Zero<Float>(),
          SpotLightPatch(disc, Float4(Zero<Float>(), One<Float>(), Zero<Float>(), One<Float>()), OneY<Float4>())
              .totalArea,
          L"behind a disc", LINE_INFO()
      );
    }

    TEST_METHOD(aPlaneIsNoLight) {
      Assert::IsFalse(FormLightGeometry::of(std::make_shared<Plane>(), Identity<MFloat4x4>()).has_value(), L"a plane",
                      LINE_INFO());
      Assert::IsFalse(FormLightGeometry::of(nullptr, Identity<MFloat4x4>()).has_value(), L"no form", LINE_INFO());
    }
  };
}
