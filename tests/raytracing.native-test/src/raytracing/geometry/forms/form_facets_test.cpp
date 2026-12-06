#include "facet_checks.h"
#include "raytracing_tests.h"

#include <raytracing/geometry/forms/Box.h>
#include <raytracing/geometry/forms/CappedCone.h>
#include <raytracing/geometry/forms/CappedTorus.h>
#include <raytracing/geometry/forms/Disc.h>
#include <raytracing/geometry/forms/Goursat.h>
#include <raytracing/geometry/forms/HexagonalPrism.h>
#include <raytracing/geometry/forms/Lathe.h>
#include <raytracing/geometry/forms/Link.h>
#include <raytracing/geometry/forms/Octahedron.h>
#include <raytracing/geometry/forms/QuarticSphere.h>
#include <raytracing/geometry/forms/RoundBox.h>
#include <raytracing/geometry/forms/RoundCone.h>
#include <raytracing/geometry/forms/RoundedCylinder.h>
#include <raytracing/geometry/forms/Sphere.h>
#include <raytracing/geometry/forms/Torus.h>
#include <raytracing/geometry/forms/TruncatedPyramid.h>
#include <raytracing/geometry/forms/form_facets.h>
#include <raytracing/geometry/forms/goursat_facets.h>
#include <raytracing/geometry/forms/lathe_facets.h>

#include <memory>
#include <numbers>
#include <string>
#include <vector>

namespace raytracer::test {
  TEST_CLASS(FormFacetsTest) {
    struct Solid {
      std::wstring name;
      std::unique_ptr<Form> form;
    };

    static std::vector<Solid> solids() {
      const auto quarter = static_cast<Float>(0.25);
      std::vector<Solid> solids;
      solids.push_back({L"sphere", std::make_unique<Sphere>(Float4(quarter, 0, -quarter, 0), static_cast<Float>(2))});
      solids.push_back({L"box", std::make_unique<Box>()});
      solids.push_back({L"cylinder", std::make_unique<CappedCone>(One<Float>(), One<Float>())});
      solids.push_back({L"cone", std::make_unique<CappedCone>(One<Float>(), Zero<Float>())});
      solids.push_back({L"capsule", std::make_unique<RoundCone>(Half<Float>(), Half<Float>())});
      solids.push_back({L"round cone", std::make_unique<RoundCone>(static_cast<Float>(0.6), static_cast<Float>(0.2))});
      solids.push_back({L"held sphere", std::make_unique<RoundCone>(One<Float>(), quarter)});
      solids.push_back(
          {L"round box", std::make_unique<RoundBox>(Float3(1, Half<Float>(), quarter), static_cast<Float>(0.2))}
      );
      solids.push_back({L"round box, a sphere", std::make_unique<RoundBox>(One<Float3>(), One<Float>())});
      solids.push_back({L"rounded cylinder", std::make_unique<RoundedCylinder>(One<Float>(), static_cast<Float>(0.2))});
      solids.push_back({L"rounded cylinder, thin", std::make_unique<RoundedCylinder>(quarter, quarter)});
      solids.push_back({L"torus", std::make_unique<Torus>(quarter)});
      solids.push_back({L"capped torus", std::make_unique<CappedTorus>(quarter, static_cast<Float>(2.0))});
      solids.push_back({L"capped torus, closed", std::make_unique<CappedTorus>(quarter, Pi<Float>())});
      solids.push_back({L"link", std::make_unique<Link>(Half<Float>(), static_cast<Float>(0.15))});
      solids.push_back({L"quartic sphere", std::make_unique<QuarticSphere>()});
      solids.push_back(
          {L"pyramid", std::make_unique<TruncatedPyramid>(Float2(1, Half<Float>()), Float2(quarter, quarter))}
      );
      solids.push_back({L"hexagonal prism", std::make_unique<HexagonalPrism>()});
      solids.push_back({L"octahedron", std::make_unique<Octahedron>()});
      return solids;
    }

  public:
    TEST_METHOD(theyLieOnTheSurfaceAndFaceOutOfIt) {
      for (const auto &solid : solids()) {
        const auto facets = formFacets(*solid.form, 48);
        Assert::IsFalse(facets.empty(), solid.name.c_str(), LINE_INFO());
        Assert::AreEqual(
            Zero<ASizeT>(), facetsOffTheSurface(*solid.form, facets, static_cast<Float>(4e-3)), solid.name.c_str(),
            LINE_INFO()
        );
      }
    }

    TEST_METHOD(theyEncloseTheSolidsVolume) {
      for (const auto &solid : solids()) {
        const auto expected = tracedVolume(*solid.form);
        Assert::AreEqual(
            expected, volumeOf(formFacets(*solid.form, 48)), 0.025 * expected, solid.name.c_str(), LINE_INFO()
        );
      }
    }

    TEST_METHOD(moreDetailComesNearerToTheSpheresArea) {
      const Sphere sphere(Zero<Float4>(), One<Float>());
      const auto area = 4.0 * std::numbers::pi;
      const auto coarse = areaOf(formFacets(sphere, 8));
      const auto fine = areaOf(formFacets(sphere, 96));
      Assert::IsTrue(coarse < fine && fine < area, L"from below", LINE_INFO());
      Assert::AreEqual(area, fine, 0.002 * area, L"96 steps", LINE_INFO());
      Assert::AreEqual(static_cast<size_t>(8 * 4 * 2 - 2 * 8), formFacets(sphere, 8).size(), L"facets", LINE_INFO());
    }

    TEST_METHOD(goursatsSurfaceAndALatheHaveTheirOwn) {
      // (goursat_facets_test.cpp and Lathe_test.cpp check them)
      Assert::AreEqual(
          goursatFacets(Goursat(static_cast<Float>(0.45)), 12, 2).size(),
          formFacets(Goursat(static_cast<Float>(0.45)), 24).size(), L"Goursat's frame", LINE_INFO()
      );
      const Lathe lathe({Float2(1, -1), Float2(Half<Float>(), 0), Float2(1, 1)});
      Assert::AreEqual(latheFacets(lathe, 24).size(), formFacets(lathe, 24).size(), L"a lathe", LINE_INFO());
    }

    TEST_METHOD(formsThatAreNoFiniteSolidsHaveNone) {
      Assert::IsTrue(formFacets(Disc(), 24).empty(), L"a disc", LINE_INFO());
      Assert::IsTrue(formFacets(Plane(), 24).empty(), L"a plane", LINE_INFO());
    }
  };
}
