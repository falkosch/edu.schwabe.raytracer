#include "raytracing_tests.h"

#include "form_ray_checks.h"

#include <raytracing/geometry/forms/HexagonalPrism.h>
#include <raytracing/geometry/forms/Octahedron.h>
#include <raytracing/geometry/forms/SlabSolid.h>
#include <raytracing/geometry/forms/TriangularPrism.h>
#include <raytracing/geometry/forms/Wedge.h>

#include <cmath>

namespace raytracer::test {
  // What the prisms, the wedge and the octahedron share
  TEST_CLASS(SlabSolidTest) {
    // Its faces are closed and flat, look outwards and lie in their slab's planes
    static void assertFacesFit(const SlabSolid &solid, const wchar_t *name) {
      for (auto index = Zero<ASizeT>(); index < 2 * SlabSolid::SlabCount; ++index) {
        const auto &face = solid.faces[index];
        const auto slab = index / 2;
        if (face.corners.empty()) {
          Assert::IsTrue(solid.lowest[slab] < -1e6f, name, LINE_INFO());
          continue;
        }
        Assert::AreEqual(1.0f, length3(face.normal), 1e-6f, name, LINE_INFO());
        const auto height = dot3(face.corners.front(), face.normal);
        Assert::AreEqual(height, index % 2 == 0 ? solid.highest[slab] : -solid.lowest[slab], 1e-6f, name, LINE_INFO());
        const auto inside = zeroW(face.corners.front() + face.corners[1] + face.corners[2]) / Float4(3.0f);
        for (auto corner = Zero<ASizeT>(); corner < face.corners.size(); ++corner) {
          const auto &here = face.corners[corner];
          const auto &next = face.corners[(corner + 1) % face.corners.size()];
          Assert::AreEqual(height, dot3(here, face.normal), 1e-6f, name, LINE_INFO());
          Assert::IsTrue(
              dot3(cross3(zeroW(here) - inside, zeroW(next) - inside), face.normal) > -1e-6f, L"counterclockwise",
              LINE_INFO()
          );
          for (const auto &other : solid.faces) {
            Assert::IsTrue(
                other.corners.empty() || dot3(here - other.corners.front(), other.normal) < 1e-6f, L"convex",
                LINE_INFO()
            );
          }
        }
      }
    }

  public:
    TEST_METHOD(facesLookOutwards) {
      assertFacesFit(HexagonalPrism(), L"hexagonal prism");
      assertFacesFit(TriangularPrism(), L"triangular prism");
      assertFacesFit(Wedge(), L"wedge");
      assertFacesFit(Octahedron(), L"octahedron");
    }

    TEST_METHOD(hitsTellTheFace) {
      const HexagonalPrism prism;
      const auto id = reinterpret_cast<ASizeT>(&prism);
      const auto origin = Float4(0.1f, 3.0f, 0.1f, 1.0f);
      const auto top = slabSolidIntersection(rayCast(origin, -OneY<Float4>()), prism, id);
      Assert::AreEqual(2.0f, top.distance, 1e-6f, L"the top", LINE_INFO());
      Assert::AreEqual(Zero<ASizeT>(), top.face, L"its face", LINE_INFO());
      const auto bottom = slabSolidIntersection(culledRayCast(origin, -OneY<Float4>(), 1), prism, id);
      Assert::AreEqual(4.0f, bottom.distance, 1e-6f, L"out of the bottom", LINE_INFO());
      Assert::AreEqual(One<ASizeT>(), bottom.face, L"the opposite face", LINE_INFO());
    }

    TEST_METHOD(fromInsideTheExitIsABackFace) {
      const Octahedron octahedron;
      const auto center = OneW<Float4>();
      const auto direction = normalize3(Float4(1.0f, 1.0f, 1.0f, 0.0f));
      Assert::AreEqual(
          std::sqrt(1.0f / 3.0f), nearestDistance(octahedron, culledRayCast(center, direction, 1)), 1e-6f,
          L"out of a face", LINE_INFO()
      );
      Assert::AreEqual(
          100.0f, nearestDistance(octahedron, culledRayCast(center, direction, -1)), L"back faces culled", LINE_INFO()
      );
    }

    TEST_METHOD(aRayFromAFaceDoesntMeetItAgain) {
      const Wedge wedge;
      const auto slope = Float4(0.0f, 0.0f, 0.3f, 1.0f);
      Assert::AreEqual(
          1.0f, nearestDistance(wedge, rayCastFrom(wedge, slope, -OneY<Float4>())), 1e-6f, L"the bottom", LINE_INFO()
      );
      Assert::AreEqual(
          100.0f, nearestDistance(wedge, rayCastFrom(wedge, slope, OneY<Float4>())), L"away from it", LINE_INFO()
      );
    }

    TEST_METHOD(missesBesideBehindAndOutOfReach) {
      const TriangularPrism prism;
      Assert::AreEqual(
          100.0f, nearestDistance(prism, rayCast(Float4(-3.0f, 0.0f, 0.55f, 1.0f), OneX<Float4>())), L"beside",
          LINE_INFO()
      );
      Assert::AreEqual(
          100.0f, nearestDistance(prism, rayCast(Float4(-3.0f, 0.0f, 0.0f, 1.0f), -OneX<Float4>())), L"behind",
          LINE_INFO()
      );
      Assert::AreEqual(
          1.5f, nearestDistance(prism, rayCast(Float4(-3.0f, 0.0f, 0.0f, 1.0f), OneX<Float4>(), 1.5f)), L"out of reach",
          LINE_INFO()
      );
    }
  };
}
