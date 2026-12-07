#include "raytracing_tests.h"

#include <raytracing/geometry/forms/Box.h>
#include <raytracing/geometry/forms/TruncatedPyramid.h>

#include <cmath>

namespace raytracer::test {
  TEST_CLASS(TruncatedPyramidTest) {
    static RayCast rayCast(const Float4 &origin, const Float4 &direction, const Int orientation = 0) {
      return RayCast{
          Ray{origin, direction}, cullingOrientationToMask(orientation), Size2(0, 0), static_cast<Float>(100)
      };
    }

    static void assertNormal(const Float4 &expected, const Float4 &actual, const wchar_t *message) {
      Assert::AreEqual(Zero<Float>(), length3(expected - actual), static_cast<Float>(1e-5), message, LINE_INFO());
    }

  public:
    TEST_METHOD(itsPlanesHaveUnitNormalsAndLieOneLanePerPlane) {
      const TruncatedPyramid pyramid(
          Float2(One<Float>(), Half<Float>()), Float2(Half<Float>(), static_cast<Float>(0.25))
      );
      alignas(YMM_ALIGNMENT) Float distances[Float8::SIZE];
      store(pyramid.geometry.laneDistances, distances);
      for (auto plane = Zero<ASizeT>(); plane < TruncatedPyramid::PlaneCount; ++plane) {
        Assert::AreEqual(
            One<Float>(), length3(pyramid.geometry.planes[plane]), static_cast<Float>(1e-6), L"unit normal", LINE_INFO()
        );
        Assert::AreEqual(w(pyramid.geometry.planes[plane]), distances[plane], L"its distance in its lane", LINE_INFO());
      }
      Assert::AreEqual(One<Float>(), distances[6], L"no plane in the lanes beyond", LINE_INFO());
      // the +x side through (1, -1) and (0.5, 1): x = 0.75 - 0.25 y
      assertNormal(
          normalize3(Float4(One<Float>(), static_cast<Float>(0.25), Zero<Float>(), Zero<Float>())),
          zeroW(pyramid.geometry.planes[2]), L"the +x side"
      );
      Assert::AreEqual(
          static_cast<Float>(0.75) / std::sqrt(static_cast<Float>(1.0625)), w(pyramid.geometry.planes[2]),
          static_cast<Float>(1e-6), L"its distance", LINE_INFO()
      );
      assertNormal(
          normalize3(Float4(Zero<Float>(), static_cast<Float>(0.125), NegativeOne<Float>(), Zero<Float>())),
          zeroW(pyramid.geometry.planes[5]), L"the -z side"
      );
    }

    TEST_METHOD(ofEqualSizesItIsTheBox) {
      const TruncatedPyramid pyramid{};
      const Box box{};
      for (const auto &[origin, direction] : {
               std::pair{
                   Float4(static_cast<Float>(0.2), static_cast<Float>(0.3), static_cast<Float>(-5), One<Float>()),
                   OneZ<Float4>()
               },
               std::pair{
                   Float4(static_cast<Float>(5), static_cast<Float>(0.1), static_cast<Float>(0.2), One<Float>()),
                   -OneX<Float4>()
               },
               std::pair{
                   Float4(static_cast<Float>(0.1), static_cast<Float>(-4), static_cast<Float>(0.3), One<Float>()),
                   OneY<Float4>()
               },
               std::pair{
                   Float4(static_cast<Float>(-3), NegativeTwo<Float>(), NegativeOne<Float>(), One<Float>()),
                   normalize3(Float4(One<Float>(), static_cast<Float>(0.7), static_cast<Float>(0.4), Zero<Float>()))
               },
           }) {
        FacetIntersection pyramidHit{};
        FacetIntersection boxHit{};
        const auto distance = pyramid.findNearestIntersection(rayCast(origin, direction), nullptr, pyramidHit);
        Assert::AreEqual(
            box.findNearestIntersection(rayCast(origin, direction), nullptr, boxHit), distance,
            static_cast<Float>(1e-5), L"distance", LINE_INFO()
        );
        assertNormal(boxHit.surfaceNormal, pyramidHit.surfaceNormal, L"normal");
        Assert::AreEqual(x(boxHit.texCoords), x(pyramidHit.texCoords), static_cast<Float>(1e-5), L"u", LINE_INFO());
        Assert::AreEqual(y(boxHit.texCoords), y(pyramidHit.texCoords), static_cast<Float>(1e-5), L"v", LINE_INFO());
      }
    }

    TEST_METHOD(itsSidesLeanWithTheSizes) {
      // half sizes 1 below and 0.5 above: at y = 0 the side x = 0.75
      const TruncatedPyramid pyramid(One<Float2>(), Half<Float2>());
      FacetIntersection hit{};
      Assert::AreEqual(
          static_cast<Float>(2.25),
          pyramid.findNearestIntersection(
              rayCast(Float4(static_cast<Float>(-3), Zero<Float>(), Zero<Float>(), One<Float>()), OneX<Float4>()),
              nullptr, hit
          ),
          static_cast<Float>(1e-5), L"distance", LINE_INFO()
      );
      assertNormal(
          normalize3(Float4(NegativeOne<Float>(), static_cast<Float>(0.25), Zero<Float>(), Zero<Float>())),
          hit.surfaceNormal, L"the -x side"
      );
      Assert::IsTrue(hit.node == &pyramid, L"node", LINE_INFO());
      // above the top's half size the ray down passes the top and meets the side
      FacetIntersection side{};
      Assert::AreEqual(
          static_cast<Float>(3.2),
          pyramid.findNearestIntersection(
              rayCast(
                  Float4(static_cast<Float>(0.8), static_cast<Float>(3), Zero<Float>(), One<Float>()), -OneY<Float4>()
              ),
              nullptr, side
          ),
          static_cast<Float>(1e-5), L"the side below the top", LINE_INFO()
      );
    }

    TEST_METHOD(aPyramidEndsInItsApex) {
      const TruncatedPyramid pyramid(One<Float2>(), Zero<Float2>());
      FacetIntersection hit{};
      Assert::AreEqual(
          static_cast<Float>(1.75),
          pyramid.findNearestIntersection(
              rayCast(Float4(NegativeTwo<Float>(), Half<Float>(), Zero<Float>(), One<Float>()), OneX<Float4>()),
              nullptr, hit
          ),
          static_cast<Float>(1e-5), L"at y = 0.5 the half size 0.25", LINE_INFO()
      );
      Assert::AreEqual(
          static_cast<Float>(100),
          pyramid.findNearestIntersection(
              rayCast(
                  Float4(NegativeTwo<Float>(), static_cast<Float>(0.9), Half<Float>(), One<Float>()), OneX<Float4>()
              ),
              nullptr, hit
          ),
          L"beside the apex", LINE_INFO()
      );
    }

    TEST_METHOD(fromInsideTheExitIsABackFace) {
      const TruncatedPyramid pyramid(One<Float2>(), Half<Float2>());
      FacetIntersection hit{};
      Assert::AreEqual(One<Float>(), pyramid.findNearestIntersection(rayCast(OneW<Float4>(), OneY<Float4>(), 1),
                                                            nullptr, hit),
                       static_cast<Float>(1e-6), L"the top from inside", LINE_INFO());
      assertNormal(OneY<Float4>(), hit.surfaceNormal, L"the top's normal");
      Assert::AreEqual(static_cast<Float>(100), pyramid.findNearestIntersection(
                                   rayCast(OneW<Float4>(), OneY<Float4>(), -1), nullptr, hit),
                       L"back faces culled", LINE_INFO());
    }

    TEST_METHOD(missesBesideBehindAndAlongAPlaneOutside) {
      const TruncatedPyramid pyramid(One<Float2>(), Half<Float2>());
      FacetIntersection hit{};
      Assert::AreEqual(
          static_cast<Float>(100),
          pyramid.findNearestIntersection(
              rayCast(
                  Float4(static_cast<Float>(-3), Zero<Float>(), static_cast<Float>(1.2), One<Float>()), OneX<Float4>()
              ),
              nullptr, hit
          ),
          L"beside", LINE_INFO()
      );
      Assert::AreEqual(
          static_cast<Float>(100),
          pyramid.findNearestIntersection(
              rayCast(Float4(static_cast<Float>(-3), Zero<Float>(), Zero<Float>(), One<Float>()), -OneX<Float4>()),
              nullptr, hit
          ),
          L"behind", LINE_INFO()
      );
      Assert::AreEqual(
          static_cast<Float>(100),
          pyramid.findNearestIntersection(
              rayCast(Float4(static_cast<Float>(-3), OneHalf<Float>(), Zero<Float>(), One<Float>()), OneX<Float4>()),
              nullptr, hit
          ),
          L"along the top's plane, above it", LINE_INFO()
      );
    }

    TEST_METHOD(aRayFromItsSurfaceSeesOnlyItsFarSide) {
      const TruncatedPyramid pyramid{};
      FacetIntersection hit{};
      const auto fromFace = RayCast{
          Ray{Float4(NegativeOne<Float>(), Zero<Float>(), Zero<Float>(), One<Float>()), OneX<Float4>()},
          Zero<Float4::VectorBoolType>(), Size2(0, reinterpret_cast<ASizeT>(&pyramid)), static_cast<Float>(100)
      };
      Assert::AreEqual(
          Two<Float>(), pyramid.findNearestIntersection(fromFace, nullptr, hit), static_cast<Float>(1e-6), L"the exit",
          LINE_INFO()
      );
    }
  };
}
