#include "facet_checks.h"
#include "raytracing_tests.h"

#include <raytracing/geometry/forms/Box.h>
#include <raytracing/geometry/forms/CappedCone.h>
#include <raytracing/geometry/forms/Plane.h>
#include <raytracing/geometry/forms/Sphere.h>
#include <raytracing/geometry/forms/Torus.h>
#include <raytracing/geometry/forms/csg/csg_facets.h>
#include <raytracing/geometry/forms/form_facets.h>

#include <memory>
#include <numbers>
#include <vector>

namespace raytracer::test {
  TEST_CLASS(CSGFacetsTest) {
    static constexpr auto Pi = std::numbers::pi;

    // the part that two unit spheres a unit apart share
    static constexpr auto LensVolume = 2.0 * Pi * 0.25 * 2.5 / 3.0;

    static TransformInfo placed(const Float3 &translation, const Float3 &scale = One<Float3>()) {
      TransformInfo transform;
      transform.translation = translation;
      transform.scale = scale;
      return transform;
    }

    static CSGOperand sphereAt(const Float x) {
      return CSGOperand(std::make_unique<Sphere>(Zero<Float4>(), One<Float>()), placed(Float3(x, 0, 0)));
    }

    static CSGNode spheres(const CSGOperation operation) {
      return CSGNode(operation, sphereAt(-Half<Float>()), sphereAt(Half<Float>()));
    }

    static void check(const Form &form, const double area, const double volume, const wchar_t *name) {
      const auto facets = formFacets(form, 48);
      Assert::AreEqual(area, areaOf(facets), 0.015 * area, name, LINE_INFO());
      Assert::AreEqual(volume, volumeOf(facets), 0.015 * volume, name, LINE_INFO());
      Assert::AreEqual(volume, tracedVolume(form), 0.01 * volume, name, LINE_INFO());
    }

  public:
    TEST_METHOD(aNodesFacetsAreItsOperandsPartsOnItsSurface) {
      // each sphere's cap in the other one has the area pi
      check(spheres(CSGOperation::Union), 6.0 * Pi, 8.0 * Pi / 3.0 - LensVolume, L"union");
      check(spheres(CSGOperation::Intersection), 2.0 * Pi, LensVolume, L"intersection");
      check(spheres(CSGOperation::Difference), 4.0 * Pi, 4.0 * Pi / 3.0 - LensVolume, L"difference");
    }

    TEST_METHOD(aHoleThroughABoxKeepsItsRim) {
      const CSGNode drilled(
          CSGOperation::Difference, CSGOperand(std::make_unique<Box>()),
          CSGOperand(
              std::make_unique<CappedCone>(One<Float>(), One<Float>()),
              placed(Zero<Float3>(), Float3(Half<Float>(), static_cast<Float>(1.5), Half<Float>()))
          )
      );
      check(drilled, 24.0 - 0.5 * Pi + 2.0 * Pi, 8.0 - 0.5 * Pi, L"a box with a hole");
      // the faces the hole doesn't meet stay two facets each
      const auto count = formFacets(drilled, 24).size();
      Assert::IsTrue(count < 400, L"24 steps", LINE_INFO());
      Assert::IsTrue(formFacets(drilled, 12).size() < count, L"12 steps", LINE_INFO());
    }

    TEST_METHOD(aPlaneCutsWithASquareAcrossTheNode) {
      const CSGNode half(
          CSGOperation::Intersection, CSGOperand(std::make_unique<Sphere>(Zero<Float4>(), One<Float>())),
          CSGOperand(std::make_unique<Plane>(OneW<Float4>(), OneY<Float4>()), placed(Float3(0, 0, 0)))
      );
      check(half, 3.0 * Pi, 2.0 * Pi / 3.0, L"half a sphere");
      const CSGNode whole(
          CSGOperation::Union, CSGOperand(std::make_unique<Sphere>(Zero<Float4>(), One<Float>())),
          CSGOperand(std::make_unique<Plane>(OneW<Float4>(), OneY<Float4>()))
      );
      Assert::IsTrue(csgFacets(whole, 24).empty(), L"not finite", LINE_INFO());
    }

    TEST_METHOD(nodesNestAndMirror) {
      // the lens, mirrored and scaled, taken out of a box
      const auto mirrored = placed(Float3(0, 1, 0), Float3(-Half<Float>(), Half<Float>(), Half<Float>()));
      const CSGNode dented(
          CSGOperation::Difference, CSGOperand(std::make_unique<Box>()),
          CSGOperand(
              std::make_unique<CSGNode>(
                  CSGOperation::Intersection, sphereAt(-Half<Float>()), sphereAt(Half<Float>())
              ),
              mirrored
          )
      );
      const auto facets = formFacets(dented, 48);
      const auto volume = tracedVolume(dented);
      Assert::AreEqual(8.0 - LensVolume / 16.0, volume, 0.01 * volume, L"traced", LINE_INFO());
      Assert::AreEqual(volume, volumeOf(facets), 0.015 * volume, L"facets", LINE_INFO());
    }

    TEST_METHOD(aLayersFacetsAreItsPositivesWithoutItsCutouts) {
      const auto half = Half<Float>();
      const auto quarter = static_cast<Float>(0.25);
      const auto ball = [&](const Float x, const bool cutout) {
        return CSGLayerOperand(
            std::make_unique<Sphere>(Zero<Float4>(), One<Float>()), placed(Float3(x, quarter, x), Float3(half)),
            cutout
        );
      };
      std::vector<CSGLayerOperand> operands;
      operands.emplace_back(std::make_unique<Box>(), placed(Zero<Float3>(), Float3(1, quarter, 1)), false);
      operands.push_back(ball(half, false));
      operands.push_back(ball(-half, true));
      const CSGLayer plate(std::move(operands));
      // half a ball on the plate and half of one out of it, each instead of its disc
      check(plate, 12.0 + 0.5 * Pi, 2.0, L"a plate");
    }

    static CSGOperand boxAt(const Float x) {
      return CSGOperand(std::make_unique<Box>(), placed(Float3(x, 0, 0)));
    }

    static CSGOperand cylinder(const Float3 &translation, const Float3 &scale) {
      return CSGOperand(std::make_unique<CappedCone>(One<Float>(), One<Float>()), placed(translation, scale));
    }

    // Flat surfaces of two operands in one place: the form's surface once, or not at all
    TEST_METHOD(surfacesThatCoincideCountOnceOrNotAtAll) {
      // boxes of 2 x 2 x 2 side by side: the face they share is inside
      check(CSGNode(CSGOperation::Union, boxAt(0), boxAt(2)), 40.0, 16.0, L"side by side");
      // half in each other: four faces of each in the other's planes
      check(CSGNode(CSGOperation::Union, boxAt(0), boxAt(1)), 32.0, 12.0, L"overlapping");
      check(CSGNode(CSGOperation::Intersection, boxAt(0), boxAt(1)), 16.0, 4.0, L"their overlap");
      check(CSGNode(CSGOperation::Difference, boxAt(0), boxAt(1)), 16.0, 4.0, L"one without the other");
      check(CSGNode(CSGOperation::Difference, boxAt(0), boxAt(2)), 24.0, 8.0, L"without its neighbor");
      // (the edges in the shared face's plane may leave slivers)
      Assert::AreEqual(
          0.0, areaOf(formFacets(CSGNode(CSGOperation::Intersection, boxAt(0), boxAt(2)), 48)), 1e-3, L"touching",
          LINE_INFO()
      );
      // a cylinder of radius 0.5 and height 1 standing on the box
      const auto half = Half<Float>();
      check(
          CSGNode(
              CSGOperation::Union, boxAt(0), cylinder(Float3(0, static_cast<Float>(1.5), 0), Float3(half))
          ),
          24.0 + Pi, 8.0 + 0.25 * Pi, L"standing on it"
      );
      // a hole as deep as the box: its ends in the box's faces
      check(
          CSGNode(CSGOperation::Difference, boxAt(0), cylinder(Zero<Float3>(), Float3(half, 1, half))),
          24.0 - 0.5 * Pi + 2.0 * Pi, 8.0 - 0.5 * Pi, L"a hole as deep"
      );
    }

    TEST_METHOD(aLayersSurfacesThatCoincideCountOnceOrNotAtAll) {
      const auto quarter = static_cast<Float>(0.25);
      const auto radius = static_cast<Float>(0.3);
      // a plate of 2 x 0.5 x 2 with a hole as deep
      std::vector<CSGLayerOperand> plate;
      plate.emplace_back(std::make_unique<Box>(), placed(Zero<Float3>(), Float3(1, quarter, 1)), false);
      plate.emplace_back(
          std::make_unique<CappedCone>(One<Float>(), One<Float>()),
          placed(Zero<Float3>(), Float3(radius, quarter, radius)), true
      );
      check(
          CSGLayer(std::move(plate)), 2.0 * (4.0 - 0.09 * Pi) + 4.0 + 0.3 * Pi, 2.0 - 0.045 * Pi,
          L"a hole as deep"
      );
      // boxes side by side, and a cutout beside them that takes nothing away
      std::vector<CSGLayerOperand> boxes;
      boxes.emplace_back(std::make_unique<Box>(), placed(Zero<Float3>()), false);
      boxes.emplace_back(std::make_unique<Box>(), placed(Float3(2, 0, 0)), false);
      boxes.emplace_back(std::make_unique<Box>(), placed(Float3(0, 2, 0)), true);
      check(CSGLayer(std::move(boxes)), 40.0, 16.0, L"side by side");
    }

    TEST_METHOD(aLayerOfTooManyOperandsHasNone) {
      std::vector<CSGLayerOperand> operands;
      for (auto index = Zero<ASizeT>(); index <= MostFacetedOperands; ++index) {
        operands.emplace_back(
            std::make_unique<Sphere>(Zero<Float4>(), One<Float>()),
            placed(Float3(static_cast<Float>(index), 0, 0)), false
        );
      }
      Assert::IsTrue(csgFacets(CSGLayer(std::move(operands)), 24).empty(), L"65 operands", LINE_INFO());
    }
  };
}
