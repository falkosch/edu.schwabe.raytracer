#include "raytracing_tests.h"

#include "form_ray_checks.h"

#include <raytracing/geometry/forms/RoundBox.h>

#include <algorithm>
#include <cmath>

namespace raytracer::test {
  TEST_CLASS(RoundBoxTest) {
    // The exact signed distance: from the core, less the rounding
    static double distanceFrom(const RoundBox &box, const double x, const double y, const double z) {
      const auto radius = static_cast<double>(box.radius);
      const auto beyondX = std::abs(x) - box.halfExtents[0] + radius;
      const auto beyondY = std::abs(y) - box.halfExtents[1] + radius;
      const auto beyondZ = std::abs(z) - box.halfExtents[2] + radius;
      const auto outside = std::hypot(std::max(beyondX, 0.0), std::max(beyondY, 0.0), std::max(beyondZ, 0.0));
      return outside + std::min(std::max({beyondX, beyondY, beyondZ}), 0.0) - radius;
    }

  public:
    TEST_METHOD(boundsAreItsHalfExtents) {
      const auto bounding = RoundBox(Float3(1.0f, 0.5f, 0.7f), 0.1f).getBounding();
      Assert::AreEqual(-0.5f, y(bounding.minimum), L"min y", LINE_INFO());
      Assert::AreEqual(0.7f, z(bounding.maximum), L"max z", LINE_INFO());
      Assert::AreEqual(1.0f, w(bounding.maximum), L"a point", LINE_INFO());
    }

    TEST_METHOD(facesAreFlatUpToTheRounding) {
      const RoundBox box(One<Float3>(), 0.25f);
      FacetIntersection hit{};
      Assert::AreEqual(
          2.0f, box.findNearestIntersection(rayCast(Float4(0.7f, 3.0f, -0.7f, 1.0f), -OneY<Float4>()), nullptr, hit),
          1e-6f, L"the top", LINE_INFO()
      );
      assertDirection(OneY<Float4>(), hit.surfaceNormal, L"up");
      Assert::IsTrue(hit.node == &box, L"node", LINE_INFO());
    }

    TEST_METHOD(edgesAreCylindersAndCornersSpheres) {
      const RoundBox box(One<Float3>(), 0.25f);
      const auto diagonal = std::sqrt(0.5f);
      FacetIntersection edge{};
      // towards the edge at x = y = 1 under 45 degrees: the cylinder around x = y = 0.75
      const auto edgeDistance = box.findNearestIntersection(
          rayCast(Float4(3.0f, 3.0f, 0.2f, 1.0f), Float4(-diagonal, -diagonal, 0.0f, 0.0f)), nullptr, edge
      );
      Assert::AreEqual(2.25f / diagonal - 0.25f, edgeDistance, 1e-5f, L"the edge", LINE_INFO());
      assertDirection(Float4(diagonal, diagonal, 0.0f, 0.0f), edge.surfaceNormal, L"across the edge");
      FacetIntersection corner{};
      const auto third = std::sqrt(1.0f / 3.0f);
      const auto cornerDistance = box.findNearestIntersection(
          rayCast(Float4(-3.0f, 3.0f, 3.0f, 1.0f), Float4(third, -third, -third, 0.0f)), nullptr, corner
      );
      Assert::AreEqual(2.25f / third - 0.25f, cornerDistance, 1e-5f, L"the corner", LINE_INFO());
      assertDirection(Float4(-third, third, third, 0.0f), corner.surfaceNormal, L"from the corner's center");
    }

    TEST_METHOD(raysPassARoundEdgeWhereASharpOneIs) {
      const RoundBox box(One<Float3>(), 0.25f);
      const auto diagonal = std::sqrt(0.5f);
      const auto direction = Float4(-diagonal, diagonal, 0.0f, 0.0f);
      // x + y = 1.95 and 1.85: the sharp edge is at 2, the round one at 1.5 + 0.25 sqrt(2) = 1.8536
      Assert::AreEqual(
          100.0f, nearestDistance(box, rayCast(Float4(2.95f, -1.0f, 0.0f, 1.0f), direction)), L"past it", LINE_INFO()
      );
      Assert::IsTrue(
          nearestDistance(box, rayCast(Float4(2.85f, -1.0f, 0.0f, 1.0f), direction)) < 100.0f, L"onto it", LINE_INFO()
      );
    }

    TEST_METHOD(fromInsideTheExitIsABackFace) {
      const RoundBox box(One<Float3>(), 0.25f);
      const auto origin = Float4(0.1f, 0.2f, 0.0f, 1.0f);
      Assert::AreEqual(
          0.9f, nearestDistance(box, culledRayCast(origin, OneX<Float4>(), 1)), 1e-6f, L"the face", LINE_INFO()
      );
      Assert::AreEqual(
          100.0f, nearestDistance(box, culledRayCast(origin, OneX<Float4>(), -1)), L"back faces culled", LINE_INFO()
      );
    }

    TEST_METHOD(missesBesideBehindAndOutOfReach) {
      const RoundBox box(One<Float3>(), 0.25f);
      Assert::AreEqual(
          100.0f, nearestDistance(box, rayCast(Float4(-3.0f, 1.1f, 0.0f, 1.0f), OneX<Float4>())), L"beside", LINE_INFO()
      );
      Assert::AreEqual(
          100.0f, nearestDistance(box, rayCast(Float4(-3.0f, 0.0f, 0.0f, 1.0f), -OneX<Float4>())), L"behind",
          LINE_INFO()
      );
      Assert::AreEqual(
          1.5f, nearestDistance(box, rayCast(Float4(-3.0f, 0.0f, 0.0f, 1.0f), OneX<Float4>(), 1.5f)), L"out of reach",
          LINE_INFO()
      );
    }

    TEST_METHOD(aRayFromAFaceDoesntMeetItAgain) {
      const RoundBox box(One<Float3>(), 0.25f);
      const auto point = Float4(0.3f, 1.0f, 0.2f, 1.0f);
      Assert::AreEqual(
          2.0f, nearestDistance(box, rayCastFrom(box, point, -OneY<Float4>())), 1e-6f, L"the far face", LINE_INFO()
      );
      Assert::AreEqual(
          100.0f, nearestDistance(box, rayCastFrom(box, point, OneY<Float4>())), L"away from it", LINE_INFO()
      );
    }

    TEST_METHOD(matchesItsDistanceFunction) {
      const Float4 shapes[] = {
          Float4(1.0f, 1.0f, 1.0f, 0.25f), Float4(1.0f, 0.5f, 0.75f, 0.125f), Float4(1.0f, 1.0f, 1.0f, 1.0f),
          Float4(1.0f, 0.25f, 0.5f, 0.25f), Float4(1.0f, 1.0f, 1.0f, 0.03f)
      };
      for (const auto &shape : shapes) {
        const RoundBox box(convert<Float3>(shape), w(shape));
        assertMatchesSignedDistance(box, [&](const double x, const double y, const double z) {
          return distanceFrom(box, x, y, z);
        });
      }
    }

    TEST_METHOD(textureCoordinatesAreTheBoxesPerFace) {
      const RoundBox box(Float3(1.0f, 0.5f, 1.0f), 0.1f);
      FacetIntersection top{};
      box.findNearestIntersection(rayCast(Float4(0.5f, 3.0f, -0.5f, 1.0f), -OneY<Float4>()), nullptr, top);
      Assert::AreEqual(0.75f, x(top.texCoords), 1e-5f, L"top: u towards +x", LINE_INFO());
      Assert::AreEqual(0.75f, y(top.texCoords), 1e-5f, L"top: v towards -z", LINE_INFO());
      FacetIntersection side{};
      box.findNearestIntersection(rayCast(Float4(3.0f, 0.25f, 0.5f, 1.0f), -OneX<Float4>()), nullptr, side);
      Assert::AreEqual(0.25f, x(side.texCoords), 1e-5f, L"+x side: u towards -z", LINE_INFO());
      Assert::AreEqual(0.75f, y(side.texCoords), 1e-5f, L"+x side: v up", LINE_INFO());
    }
  };
}
