#include "raytracing_tests.h"

#include <raytracing/geometry/forms/Box.h>
#include <raytracing/geometry/forms/CappedCone.h>
#include <raytracing/geometry/forms/Goursat.h>
#include <raytracing/geometry/forms/Octahedron.h>
#include <raytracing/geometry/forms/meshes/Mesh.h>
#include <raytracing/shading/FacetEmitter.h>
#include <raytracing/shading/FacetTreeEmitter.h>
#include <raytracing/shading/FormLightGeometry.h>
#include <raytracing/shading/LightInfo.h>
#include <raytracing/shading/SpotLightPatch.h>
#include <raytracing/shading/SurfaceLightView.h>

#include <cmath>
#include <memory>
#include <numbers>
#include <vector>

namespace raytracer::test {
  TEST_CLASS(FacetTreeEmitterTest) {
    struct View {
      Float4 point;
      Float4 normal;
    };

    // Below the facets, beside them, right at them and far away, facing them and obliquely (relative to the light)
    static std::vector<View> views() {
      const auto towards = [](const Float4 &point) { return normalize3(-zeroW(point)); };
      const auto oblique = normalize3(Float4(static_cast<Float>(0.9), static_cast<Float>(0.5), static_cast<Float>(0.7), Zero<Float>()));
      std::vector<View> result;
      for (const auto &point :
           {Float4(Zero<Float>(), static_cast<Float>(-2), Zero<Float>(), Zero<Float>()),
            Float4(static_cast<Float>(1.2), static_cast<Float>(-0.3), static_cast<Float>(0.4), Zero<Float>()),
            Float4(static_cast<Float>(0.1), static_cast<Float>(-0.56), static_cast<Float>(0.15), Zero<Float>()),
            Float4(static_cast<Float>(4), static_cast<Float>(3), static_cast<Float>(-2), Zero<Float>())}) {
        result.push_back({point, towards(point)});
        result.push_back({point, normalize3(towards(point) + oblique * Float4(static_cast<Float>(1.2)))});
      }
      return result;
    }

    // What the tree's samples bring to a view per radiance, the share of them whose density isn't that of their
    // sample, and the share of them that have a point
    struct Brought {
      double light;
      double offDensities;
      double points;
      // the deviation of what a sample brings per the mean
      double spread;
    };

    static Brought brought(const FacetTreeEmitter &tree, const View &view, const ASizeT samples = 16384) {
      const auto seen = tree.viewFrom(view.point, view.normal);
      const auto offset = sequenceOffset2D(7);
      Brought result{};
      for (ASizeT first = 0; first < samples; first += Float8::SIZE) {
        Float8 xiX, xiY;
        sequencePoints2D(offset, first, xiX, xiY);
        const auto points = tree.sample(seen, sequencePoints1D(11, first), xiX, xiY);
        for (ASizeT lane = 0; lane < Float8::SIZE; ++lane) {
          const auto solidAngle = points.solidAngles[lane];
          if (!(solidAngle > Zero<Float>())) {
            continue;
          }
          const auto toPoint = convert<Float4>(aos(points.toPoints, lane));
          const auto distance = length3(toPoint);
          const auto sampleLight =
              static_cast<double>(std::max(dot3(toPoint, view.normal) / distance, Zero<Float>()) * solidAngle);
          result.light += sampleLight;
          result.spread += sampleLight * sampleLight;
          const auto density = tree.density(seen, toPoint, static_cast<Float>(1e-3) * std::max(distance, One<Float>()));
          result.offDensities += std::abs(density * solidAngle - One<Float>()) > static_cast<Float>(0.02) ? 1.0 : 0.0;
          result.points += 1.0;
        }
      }
      const auto mean = result.light / static_cast<double>(samples);
      return {mean, result.offDensities / std::max(result.points, 1.0), result.points / static_cast<double>(samples),
              std::sqrt(std::max(result.spread / static_cast<double>(samples) / std::max(mean * mean, 1e-30) - 1.0, 0.0))};
    }

    static void assertBringsTheFacetsLight(const Form &form, const wchar_t *name, const double tolerance = 0.02) {
      const auto facets = FacetEmitter::of(form, scale(Identity<MFloat4x4>(), Float3(Half<Float>())));
      Assert::IsTrue(facets.has_value(), name, LINE_INFO());
      const auto tree = FacetTreeEmitter::of(*facets);
      Assert::AreEqual(static_cast<double>(facets->area()), static_cast<double>(tree.area()), 1e-4, name, LINE_INFO());
      for (const auto &view : views()) {
        const auto expected = static_cast<double>(facets->viewFrom(view.point, view.normal).projectedSolidAngle);
        const auto found = brought(tree, view);
        Assert::AreEqual(expected, found.light, tolerance * expected + 1e-5, name, LINE_INFO());
        // but for points right at an edge, which both of its sides hold
        Assert::IsTrue(found.offDensities <= 0.01, name, LINE_INFO());
      }
    }

    // A cylinder of radius 1 from -1 to 1 as a mesh of so many sides
    static std::shared_ptr<const Form> cylinderMesh(const ASizeT sides) {
      std::vector<Float2> outline;
      for (ASizeT side = 0; side < sides; ++side) {
        const auto turn = 2.0 * std::numbers::pi * static_cast<double>(side) / static_cast<double>(sides);
        outline.emplace_back(static_cast<Float>(std::cos(turn)), static_cast<Float>(std::sin(turn)));
      }
      return std::shared_ptr<const Form>(Mesh::buildLoftMesh(outline, outline));
    }

    static LightInfo formLight(std::shared_ptr<const Form> form) {
      LightInfo light{};
      light.position = Float4(Zero<Float>(), Two<Float>(), Zero<Float>(), One<Float>());
      light.form = FormLightGeometry::of(std::move(form), scale(Identity<MFloat4x4>(), Float3(static_cast<Float>(0.3))));
      Assert::IsTrue(light.isForm(), L"it can be a light", LINE_INFO());
      return light;
    }

  public:
    // The mean of what the samples bring is the light of all facets, which a few facets have exactly; the density of a
    // sample's point is that of the sample
    TEST_METHOD(itsSamplesBringTheFacetsLight) {
      assertBringsTheFacetsLight(*Mesh::buildCubeMesh(), L"a cube of 12 facets");
      assertBringsTheFacetsLight(Octahedron(), L"an octahedron");
      assertBringsTheFacetsLight(Goursat(), L"a Goursat surface's 576 facets", 0.03);
      assertBringsTheFacetsLight(*cylinderMesh(96), L"a cylinder of 96 sides", 0.03);
    }

    // Few samples are lost to parts of the tree none of whose facets light the point (a part counts by what its
    // facets show the point from its middle), and what a sample brings deviates by about half the mean: seen from a
    // distance. A point right at a cap, whose facets are a fan of slivers all across it, loses more.
    TEST_METHOD(itsSamplesGoToFacetsThatLight) {
      const auto facets = FacetEmitter::of(*cylinderMesh(96), scale(Identity<MFloat4x4>(), Float3(Half<Float>())));
      const auto tree = FacetTreeEmitter::of(*facets);
      for (const auto &view : views()) {
        if (length3(view.point) >= One<Float>()) {
          const auto found = brought(tree, view);
          Assert::IsTrue(found.points > 0.85, L"most samples have a point", LINE_INFO());
          Assert::IsTrue(found.spread < 1.1, L"the samples bring about as much", LINE_INFO());
        }
      }
    }

    // A point behind all facets (inside a closed mesh) gets no samples (its estimate is a bound by the nodes' boxes)
    TEST_METHOD(aPointThatSeesNoFacetGetsNoSamples) {
      const auto facets = FacetEmitter::of(*Mesh::buildCubeMesh(), Identity<MFloat4x4>());
      Assert::IsTrue(facets.has_value(), L"the cube mesh has facets", LINE_INFO());
      const auto tree = FacetTreeEmitter::of(*facets);
      const View inside{Zero<Float4>(), OneY<Float4>()};
      Assert::AreEqual(0.0, brought(tree, inside).points, L"inside it", LINE_INFO());
    }

    // An open mesh has each facet twice, once turned around: a point on either side gets samples
    TEST_METHOD(anOpenMeshLightsFromBothSides) {
      const auto facets = FacetEmitter::of(*Mesh::buildPlaneMesh(), Identity<MFloat4x4>());
      Assert::IsTrue(facets.has_value(), L"the plane mesh has facets", LINE_INFO());
      Assert::AreEqual(ASizeT{4}, facets->facets.size(), L"its two facets twice", LINE_INFO());
      Assert::AreEqual(
          Two<Float>() * (facets->facets[0].area + facets->facets[1].area), facets->area(), static_cast<Float>(1e-5),
          L"both sides", LINE_INFO()
      );
      Assert::AreEqual(
          NegativeOne<Float>(), dot3(facets->facets[0].normal, facets->facets[2].normal), static_cast<Float>(1e-5),
          L"turned around", LINE_INFO()
      );
      const auto closed = FacetEmitter::of(*Mesh::buildCubeMesh(), Identity<MFloat4x4>());
      Assert::AreEqual(ASizeT{12}, closed->facets.size(), L"a closed mesh's once", LINE_INFO());
      const auto tree = FacetTreeEmitter::of(*facets);
      const auto normal = normalize3(convert<Float4>(aos(tree.blocks.front().normals, Zero<ASizeT>())));
      const View behind{-normal, normal};
      const View before{normal, -normal};
      Assert::IsTrue(brought(tree, behind).points > 0.99, L"behind it", LINE_INFO());
      Assert::IsTrue(brought(tree, before).points > 0.99, L"before it", LINE_INFO());
      Assert::AreEqual(
          static_cast<double>(tree.irradianceEstimate(tree.viewFrom(before.point, before.normal))),
          static_cast<double>(tree.irradianceEstimate(tree.viewFrom(behind.point, behind.normal))), 1e-5,
          L"as much on either side", LINE_INFO()
      );
      const auto view = facets->viewFrom(behind.point, behind.normal);
      Assert::AreEqual(
          static_cast<double>(facets->viewFrom(before.point, before.normal).projectedSolidAngle),
          static_cast<double>(view.projectedSolidAngle), 1e-5, L"the facets' exact light too", LINE_INFO()
      );
      Assert::IsTrue(view.projectedSolidAngle > static_cast<Float>(0.1), L"which is light", LINE_INFO());
    }

    // A mesh of more facets than a light weighs one by one lights by a tree over them: as the cylinder it is
    TEST_METHOD(aFineMeshLightsByATreeOfItsFacets) {
      const auto mesh = formLight(cylinderMesh(200));
      Assert::IsTrue(std::holds_alternative<FacetTreeEmitter>(mesh.form->emitter), L"a tree", LINE_INFO());
      const auto cylinder = formLight(std::make_shared<CappedCone>(One<Float>(), One<Float>()));
      const auto area = 6.0 * std::numbers::pi * 0.09;
      Assert::AreEqual(area, static_cast<double>(mesh.form->emittingArea), 0.02 * area, L"its area", LINE_INFO());

      for (const auto &[fromLight, normal] : views()) {
        const auto point = oneW(fromLight + zeroW(mesh.position));
        const auto expected = static_cast<double>(SpotLightPatch(cylinder, point, normal).projectedSolidAngle);
        const SurfaceLightView view(mesh, point, normal);
        Assert::IsTrue(view.estimated && view.picks(), L"an estimate, a third variable", LINE_INFO());

        constexpr ASizeT Samples = 16384;
        const auto offset = sequenceOffset2D(7);
          auto light = 0.0;
        auto offDensities = 0;
        for (ASizeT first = 0; first < Samples; first += Float8::SIZE) {
          Float8 xiX, xiY;
          sequencePoints2D(offset, first, xiX, xiY);
          const auto samples = view.sample(xiX, xiY, sequencePoints1D(11, first));
          for (ASizeT lane = 0; lane < Float8::SIZE; ++lane) {
            const auto solidAngle = samples.solidAngles[lane];
            if (!(solidAngle > Zero<Float>())) {
              continue;
            }
            const auto direction = convert<Float4>(aos(samples.directions, lane));
            light += static_cast<double>(std::max(dot3(direction, normal), Zero<Float>()) * solidAngle) / Samples;
            const auto density = view.density(direction * Float4(samples.distances[lane]));
            offDensities += std::abs(density * solidAngle - One<Float>()) > static_cast<Float>(0.02) ? 1 : 0;
          }
        }
        Assert::AreEqual(expected, light, 0.03 * expected + 1e-5, L"the cylinder's light", LINE_INFO());
        // a sliver's sample may lie on its edge in single precision (one in a hundred of the side's, 0.6 by 0.01 seen
        // from 1 away), where the density is either neighbour's
        Assert::IsTrue(offDensities <= static_cast<int>(0.02 * Samples), L"the samples' densities", LINE_INFO());
        // the estimate bounds the light within the spheres around the facets
        Assert::IsTrue(
            static_cast<double>(view.projectedSolidAngle) >= 0.5 * expected, L"the estimate isn't far below", LINE_INFO()
        );
      }
    }
  };
}
