#include "raytracing_tests.h"

#include <raytracing/geometry/forms/Box.h>
#include <raytracing/geometry/forms/TruncatedPyramid.h>

#include <cmath>

namespace raytracer::test {
  TEST_CLASS(TruncatedPyramidTest) {
    static RayCast rayCast(const Float4 &origin, const Float4 &direction, const Int orientation = 0) {
      return RayCast{Ray{origin, direction}, cullingOrientationToMask(orientation), Size2(0, 0), 100.0f};
    }

    static void assertNormal(const Float4 &expected, const Float4 &actual, const wchar_t *message) {
      Assert::AreEqual(0.0f, length3(expected - actual), 1e-5f, message, LINE_INFO());
    }

  public:
    TEST_METHOD(itsPlanesHaveUnitNormalsAndLieOneLanePerPlane) {
      const TruncatedPyramid pyramid(Float2(1.0f, 0.5f), Float2(0.5f, 0.25f));
      alignas(YMM_ALIGNMENT) Float distances[Float8::SIZE];
      store(pyramid.laneDistances, distances);
      for (auto plane = Zero<ASizeT>(); plane < TruncatedPyramid::PlaneCount; ++plane) {
        Assert::AreEqual(1.0f, length3(pyramid.planes[plane]), 1e-6f, L"unit normal", LINE_INFO());
        Assert::AreEqual(w(pyramid.planes[plane]), distances[plane], L"its distance in its lane", LINE_INFO());
      }
      Assert::AreEqual(1.0f, distances[6], L"no plane in the lanes beyond", LINE_INFO());
      // the +x side through (1, -1) and (0.5, 1): x = 0.75 - 0.25 y
      assertNormal(normalize3(Float4(1.0f, 0.25f, 0.0f, 0.0f)), zeroW(pyramid.planes[2]), L"the +x side");
      Assert::AreEqual(0.75f / std::sqrt(1.0625f), w(pyramid.planes[2]), 1e-6f, L"its distance", LINE_INFO());
      assertNormal(normalize3(Float4(0.0f, 0.125f, -1.0f, 0.0f)), zeroW(pyramid.planes[5]), L"the -z side");
    }

    TEST_METHOD(ofEqualSizesItIsTheBox) {
      const TruncatedPyramid pyramid{};
      const Box box{};
      for (const auto &[origin, direction] : {
             std::pair{Float4(0.2f, 0.3f, -5.0f, 1.0f), OneZ<Float4>()},
             std::pair{Float4(5.0f, 0.1f, 0.2f, 1.0f), -OneX<Float4>()},
             std::pair{Float4(0.1f, -4.0f, 0.3f, 1.0f), OneY<Float4>()},
             std::pair{Float4(-3.0f, -2.0f, -1.0f, 1.0f), normalize3(Float4(1.0f, 0.7f, 0.4f, 0.0f))},
           }) {
        FacetIntersection pyramidHit{};
        FacetIntersection boxHit{};
        const auto distance = pyramid.findNearestIntersection(rayCast(origin, direction), nullptr, pyramidHit);
        Assert::AreEqual(box.findNearestIntersection(rayCast(origin, direction), nullptr, boxHit), distance, 1e-5f,
                         L"distance", LINE_INFO());
        assertNormal(boxHit.surfaceNormal, pyramidHit.surfaceNormal, L"normal");
        Assert::AreEqual(x(boxHit.texCoords), x(pyramidHit.texCoords), 1e-5f, L"u", LINE_INFO());
        Assert::AreEqual(y(boxHit.texCoords), y(pyramidHit.texCoords), 1e-5f, L"v", LINE_INFO());
      }
    }

    TEST_METHOD(itsSidesLeanWithTheSizes) {
      // half sizes 1 below and 0.5 above: at y = 0 the side x = 0.75
      const TruncatedPyramid pyramid(Float2(1.0f, 1.0f), Float2(0.5f, 0.5f));
      FacetIntersection hit{};
      Assert::AreEqual(2.25f, pyramid.findNearestIntersection(rayCast(Float4(-3.0f, 0.0f, 0.0f, 1.0f), OneX<Float4>()),
                                                             nullptr, hit),
                       1e-5f, L"distance", LINE_INFO());
      assertNormal(normalize3(Float4(-1.0f, 0.25f, 0.0f, 0.0f)), hit.surfaceNormal, L"the -x side");
      Assert::IsTrue(hit.node == &pyramid, L"node", LINE_INFO());
      // above the top's half size the ray down passes the top and meets the side
      FacetIntersection side{};
      Assert::AreEqual(3.2f, pyramid.findNearestIntersection(rayCast(Float4(0.8f, 3.0f, 0.0f, 1.0f), -OneY<Float4>()),
                                                            nullptr, side),
                       1e-5f, L"the side below the top", LINE_INFO());
    }

    TEST_METHOD(aPyramidEndsInItsApex) {
      const TruncatedPyramid pyramid(Float2(1.0f, 1.0f), Float2(0.0f, 0.0f));
      FacetIntersection hit{};
      Assert::AreEqual(1.75f, pyramid.findNearestIntersection(rayCast(Float4(-2.0f, 0.5f, 0.0f, 1.0f), OneX<Float4>()),
                                                             nullptr, hit),
                       1e-5f, L"at y = 0.5 the half size 0.25", LINE_INFO());
      Assert::AreEqual(100.0f, pyramid.findNearestIntersection(rayCast(Float4(-2.0f, 0.9f, 0.5f, 1.0f), OneX<Float4>()),
                                                              nullptr, hit),
                       L"beside the apex", LINE_INFO());
    }

    TEST_METHOD(fromInsideTheExitIsABackFace) {
      const TruncatedPyramid pyramid(Float2(1.0f, 1.0f), Float2(0.5f, 0.5f));
      FacetIntersection hit{};
      Assert::AreEqual(1.0f, pyramid.findNearestIntersection(rayCast(Float4(0.0f, 0.0f, 0.0f, 1.0f), OneY<Float4>(), 1),
                                                            nullptr, hit),
                       1e-6f, L"the top from inside", LINE_INFO());
      assertNormal(OneY<Float4>(), hit.surfaceNormal, L"the top's normal");
      Assert::AreEqual(100.0f, pyramid.findNearestIntersection(
                                   rayCast(Float4(0.0f, 0.0f, 0.0f, 1.0f), OneY<Float4>(), -1), nullptr, hit),
                       L"back faces culled", LINE_INFO());
    }

    TEST_METHOD(missesBesideBehindAndAlongAPlaneOutside) {
      const TruncatedPyramid pyramid(Float2(1.0f, 1.0f), Float2(0.5f, 0.5f));
      FacetIntersection hit{};
      Assert::AreEqual(100.0f, pyramid.findNearestIntersection(rayCast(Float4(-3.0f, 0.0f, 1.2f, 1.0f), OneX<Float4>()),
                                                              nullptr, hit),
                       L"beside", LINE_INFO());
      Assert::AreEqual(100.0f, pyramid.findNearestIntersection(rayCast(Float4(-3.0f, 0.0f, 0.0f, 1.0f), -OneX<Float4>()),
                                                              nullptr, hit),
                       L"behind", LINE_INFO());
      Assert::AreEqual(100.0f, pyramid.findNearestIntersection(rayCast(Float4(-3.0f, 1.5f, 0.0f, 1.0f), OneX<Float4>()),
                                                              nullptr, hit),
                       L"along the top's plane, above it", LINE_INFO());
    }

    TEST_METHOD(aRayFromItsSurfaceSeesOnlyItsFarSide) {
      const TruncatedPyramid pyramid{};
      FacetIntersection hit{};
      const auto fromFace = RayCast{
          Ray{Float4(-1.0f, 0.0f, 0.0f, 1.0f), OneX<Float4>()}, Zero<Float4::VectorBoolType>(),
          Size2(0, reinterpret_cast<ASizeT>(&pyramid)), 100.0f
      };
      Assert::AreEqual(2.0f, pyramid.findNearestIntersection(fromFace, nullptr, hit), 1e-6f, L"the exit", LINE_INFO());
    }
  };
}
