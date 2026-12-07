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
          Assert::IsTrue(solid.geometry.lowest[slab] < static_cast<Float>(-1e6), name, LINE_INFO());
          continue;
        }
        Assert::AreEqual(One<Float>(), length3(face.normal), static_cast<Float>(1e-6), name, LINE_INFO());
        const auto height = dot3(face.corners.front(), face.normal);
        Assert::AreEqual(
            height, index % 2 == 0 ? solid.geometry.highest[slab] : -solid.geometry.lowest[slab],
            static_cast<Float>(1e-6), name, LINE_INFO()
        );
        const auto inside =
            zeroW(face.corners.front() + face.corners[1] + face.corners[2]) / Float4(static_cast<Float>(3));
        for (auto corner = Zero<ASizeT>(); corner < face.corners.size(); ++corner) {
          const auto &here = face.corners[corner];
          const auto &next = face.corners[(corner + 1) % face.corners.size()];
          Assert::AreEqual(height, dot3(here, face.normal), static_cast<Float>(1e-6), name, LINE_INFO());
          Assert::IsTrue(
              dot3(cross3(zeroW(here) - inside, zeroW(next) - inside), face.normal) > static_cast<Float>(-1e-6),
              L"counterclockwise", LINE_INFO()
          );
          for (const auto &other : solid.faces) {
            Assert::IsTrue(
                other.corners.empty() || dot3(here - other.corners.front(), other.normal) < static_cast<Float>(1e-6),
                L"convex", LINE_INFO()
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
      const auto origin = Float4(static_cast<Float>(0.1), static_cast<Float>(3), static_cast<Float>(0.1), One<Float>());
      const auto top = nearestIntersection(rayCast(origin, -OneY<Float4>()), prism.geometry, id);
      Assert::AreEqual(Two<Float>(), top.distance, static_cast<Float>(1e-6), L"the top", LINE_INFO());
      Assert::AreEqual(Zero<ASizeT>(), top.face, L"its face", LINE_INFO());
      const auto bottom = nearestIntersection(culledRayCast(origin, -OneY<Float4>(), 1), prism.geometry, id);
      Assert::AreEqual(
          static_cast<Float>(4), bottom.distance, static_cast<Float>(1e-6), L"out of the bottom", LINE_INFO()
      );
      Assert::AreEqual(One<ASizeT>(), bottom.face, L"the opposite face", LINE_INFO());
    }

    TEST_METHOD(fromInsideTheExitIsABackFace) {
      const Octahedron octahedron;
      const auto center = OneW<Float4>();
      const auto direction = normalize3(zeroW(One<Float4>()));
      Assert::AreEqual(
          std::sqrt(static_cast<Float>(1.0 / 3.0)), nearestDistance(octahedron, culledRayCast(center, direction, 1)),
          static_cast<Float>(1e-6), L"out of a face", LINE_INFO()
      );
      Assert::AreEqual(
          static_cast<Float>(100), nearestDistance(octahedron, culledRayCast(center, direction, -1)),
          L"back faces culled", LINE_INFO()
      );
    }

    TEST_METHOD(aRayFromAFaceDoesntMeetItAgain) {
      const Wedge wedge;
      const auto slope = Float4(Zero<Float>(), Zero<Float>(), static_cast<Float>(0.3), One<Float>());
      Assert::AreEqual(
          One<Float>(), nearestDistance(wedge, rayCastFrom(wedge, slope, -OneY<Float4>())), static_cast<Float>(1e-6),
          L"the bottom", LINE_INFO()
      );
      Assert::AreEqual(
          static_cast<Float>(100), nearestDistance(wedge, rayCastFrom(wedge, slope, OneY<Float4>())), L"away from it",
          LINE_INFO()
      );
    }

    TEST_METHOD(missesBesideBehindAndOutOfReach) {
      const TriangularPrism prism;
      Assert::AreEqual(
          static_cast<Float>(100),
          nearestDistance(
              prism,
              rayCast(
                  Float4(static_cast<Float>(-3), Zero<Float>(), static_cast<Float>(0.55), One<Float>()), OneX<Float4>()
              )
          ),
          L"beside", LINE_INFO()
      );
      Assert::AreEqual(
          static_cast<Float>(100),
          nearestDistance(
              prism,
              rayCast(Float4(static_cast<Float>(-3), Zero<Float>(), Zero<Float>(), One<Float>()), -OneX<Float4>())
          ),
          L"behind", LINE_INFO()
      );
      Assert::AreEqual(
          OneHalf<Float>(),
          nearestDistance(
              prism, rayCast(
                         Float4(static_cast<Float>(-3), Zero<Float>(), Zero<Float>(), One<Float>()), OneX<Float4>(),
                         OneHalf<Float>()
                     )
          ),
          L"out of reach", LINE_INFO()
      );
    }
  };
}
