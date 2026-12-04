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
      const auto bounding =
          RoundBox(Float3(One<Float>(), Half<Float>(), static_cast<Float>(0.7)), static_cast<Float>(0.1)).getBounding();
      Assert::AreEqual(-Half<Float>(), y(bounding.minimum), L"min y", LINE_INFO());
      Assert::AreEqual(static_cast<Float>(0.7), z(bounding.maximum), L"max z", LINE_INFO());
      Assert::AreEqual(One<Float>(), w(bounding.maximum), L"a point", LINE_INFO());
    }

    TEST_METHOD(facesAreFlatUpToTheRounding) {
      const RoundBox box(One<Float3>(), static_cast<Float>(0.25));
      FacetIntersection hit{};
      Assert::AreEqual(
          Two<Float>(),
          box.findNearestIntersection(
              rayCast(
                  Float4(static_cast<Float>(0.7), static_cast<Float>(3), static_cast<Float>(-0.7), One<Float>()),
                  -OneY<Float4>()
              ),
              nullptr, hit
          ),
          static_cast<Float>(1e-6), L"the top", LINE_INFO()
      );
      assertDirection(OneY<Float4>(), hit.surfaceNormal, L"up");
      Assert::IsTrue(hit.node == &box, L"node", LINE_INFO());
    }

    TEST_METHOD(edgesAreCylindersAndCornersSpheres) {
      const RoundBox box(One<Float3>(), static_cast<Float>(0.25));
      const auto diagonal = std::sqrt(Half<Float>());
      FacetIntersection edge{};
      // towards the edge at x = y = 1 under 45 degrees: the cylinder around x = y = 0.75
      const auto edgeDistance = box.findNearestIntersection(
          rayCast(
              Float4(static_cast<Float>(3), static_cast<Float>(3), static_cast<Float>(0.2), One<Float>()),
              Float4(-diagonal, -diagonal, Zero<Float>(), Zero<Float>())
          ),
          nullptr, edge
      );
      Assert::AreEqual(
          static_cast<Float>(2.25) / diagonal - static_cast<Float>(0.25), edgeDistance, static_cast<Float>(1e-5),
          L"the edge", LINE_INFO()
      );
      assertDirection(Float4(diagonal, diagonal, Zero<Float>(), Zero<Float>()), edge.surfaceNormal, L"across the edge");
      FacetIntersection corner{};
      const auto third = std::sqrt(static_cast<Float>(1.0 / 3.0));
      const auto cornerDistance = box.findNearestIntersection(
          rayCast(
              Float4(static_cast<Float>(-3), static_cast<Float>(3), static_cast<Float>(3), One<Float>()),
              Float4(third, -third, -third, Zero<Float>())
          ),
          nullptr, corner
      );
      Assert::AreEqual(
          static_cast<Float>(2.25) / third - static_cast<Float>(0.25), cornerDistance, static_cast<Float>(1e-5),
          L"the corner", LINE_INFO()
      );
      assertDirection(Float4(-third, third, third, Zero<Float>()), corner.surfaceNormal, L"from the corner's center");
    }

    TEST_METHOD(raysPassARoundEdgeWhereASharpOneIs) {
      const RoundBox box(One<Float3>(), static_cast<Float>(0.25));
      const auto diagonal = std::sqrt(Half<Float>());
      const auto direction = Float4(-diagonal, diagonal, Zero<Float>(), Zero<Float>());
      // x + y = 1.95 and 1.85: the sharp edge is at 2, the round one at 1.5 + 0.25 sqrt(2) = 1.8536
      Assert::AreEqual(
          static_cast<Float>(100),
          nearestDistance(
              box,
              rayCast(Float4(static_cast<Float>(2.95), NegativeOne<Float>(), Zero<Float>(), One<Float>()), direction)
          ),
          L"past it", LINE_INFO()
      );
      Assert::IsTrue(
          nearestDistance(
              box,
              rayCast(Float4(static_cast<Float>(2.85), NegativeOne<Float>(), Zero<Float>(), One<Float>()), direction)
          ) < static_cast<Float>(100),
          L"onto it", LINE_INFO()
      );
    }

    TEST_METHOD(fromInsideTheExitIsABackFace) {
      const RoundBox box(One<Float3>(), static_cast<Float>(0.25));
      const auto origin = Float4(static_cast<Float>(0.1), static_cast<Float>(0.2), Zero<Float>(), One<Float>());
      Assert::AreEqual(
          static_cast<Float>(0.9), nearestDistance(box, culledRayCast(origin, OneX<Float4>(), 1)),
          static_cast<Float>(1e-6), L"the face", LINE_INFO()
      );
      Assert::AreEqual(
          static_cast<Float>(100), nearestDistance(box, culledRayCast(origin, OneX<Float4>(), -1)),
          L"back faces culled", LINE_INFO()
      );
    }

    TEST_METHOD(missesBesideBehindAndOutOfReach) {
      const RoundBox box(One<Float3>(), static_cast<Float>(0.25));
      Assert::AreEqual(
          static_cast<Float>(100),
          nearestDistance(
              box,
              rayCast(
                  Float4(static_cast<Float>(-3), static_cast<Float>(1.1), Zero<Float>(), One<Float>()), OneX<Float4>()
              )
          ),
          L"beside", LINE_INFO()
      );
      Assert::AreEqual(
          static_cast<Float>(100),
          nearestDistance(
              box, rayCast(Float4(static_cast<Float>(-3), Zero<Float>(), Zero<Float>(), One<Float>()), -OneX<Float4>())
          ),
          L"behind", LINE_INFO()
      );
      Assert::AreEqual(
          OneHalf<Float>(),
          nearestDistance(
              box, rayCast(
                       Float4(static_cast<Float>(-3), Zero<Float>(), Zero<Float>(), One<Float>()), OneX<Float4>(),
                       OneHalf<Float>()
                   )
          ),
          L"out of reach", LINE_INFO()
      );
    }

    TEST_METHOD(aRayFromAFaceDoesntMeetItAgain) {
      const RoundBox box(One<Float3>(), static_cast<Float>(0.25));
      const auto point = Float4(static_cast<Float>(0.3), One<Float>(), static_cast<Float>(0.2), One<Float>());
      Assert::AreEqual(
          Two<Float>(), nearestDistance(box, rayCastFrom(box, point, -OneY<Float4>())), static_cast<Float>(1e-6),
          L"the far face", LINE_INFO()
      );
      Assert::AreEqual(
          static_cast<Float>(100), nearestDistance(box, rayCastFrom(box, point, OneY<Float4>())), L"away from it",
          LINE_INFO()
      );
    }

    TEST_METHOD(matchesItsDistanceFunction) {
      const Float4 shapes[] = {
          Float4(One<Float>(), One<Float>(), One<Float>(), static_cast<Float>(0.25)),
          Float4(One<Float>(), Half<Float>(), static_cast<Float>(0.75), static_cast<Float>(0.125)), One<Float4>(),
          Float4(One<Float>(), static_cast<Float>(0.25), Half<Float>(), static_cast<Float>(0.25)),
          Float4(One<Float>(), One<Float>(), One<Float>(), static_cast<Float>(0.03))
      };
      for (const auto &shape : shapes) {
        const RoundBox box(convert<Float3>(shape), w(shape));
        assertMatchesSignedDistance(box, [&](const double x, const double y, const double z) {
          return distanceFrom(box, x, y, z);
        });
      }
    }

    TEST_METHOD(textureCoordinatesAreTheBoxesPerFace) {
      const RoundBox box(Float3(One<Float>(), Half<Float>(), One<Float>()), static_cast<Float>(0.1));
      FacetIntersection top{};
      box.findNearestIntersection(
          rayCast(Float4(Half<Float>(), static_cast<Float>(3), -Half<Float>(), One<Float>()), -OneY<Float4>()), nullptr,
          top
      );
      Assert::AreEqual(
          static_cast<Float>(0.75), x(top.texCoords), static_cast<Float>(1e-5), L"top: u towards +x", LINE_INFO()
      );
      Assert::AreEqual(
          static_cast<Float>(0.75), y(top.texCoords), static_cast<Float>(1e-5), L"top: v towards -z", LINE_INFO()
      );
      FacetIntersection side{};
      box.findNearestIntersection(
          rayCast(
              Float4(static_cast<Float>(3), static_cast<Float>(0.25), Half<Float>(), One<Float>()), -OneX<Float4>()
          ),
          nullptr, side
      );
      Assert::AreEqual(
          static_cast<Float>(0.25), x(side.texCoords), static_cast<Float>(1e-5), L"+x side: u towards -z", LINE_INFO()
      );
      Assert::AreEqual(
          static_cast<Float>(0.75), y(side.texCoords), static_cast<Float>(1e-5), L"+x side: v up", LINE_INFO()
      );
    }
  };
}
