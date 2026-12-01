#include "raytracing_tests.h"

#include <raytracing/geometry/forms/Disc.h>

namespace raytracer::test {
  TEST_CLASS(DiscTest) {
    static RayCast rayCast(const Float4 &origin, const Float4 &direction, const Float maxDistance = 100.0f) {
      return RayCast{Ray{origin, direction}, Zero<Float4::VectorBoolType>(), Size2(0, 0), maxDistance};
    }

    // culls front faces only, as a ray inside a transmissive object does
    static RayCast insideRayCast(const Float4 &origin, const Float4 &direction) {
      const auto culling =
          blend<false, true, false, false>(Zero<Float4::VectorBoolType>(), MaskAll<Float4::VectorBoolType>());
      return RayCast{Ray{origin, direction}, culling, Size2(0, 0), 100.0f};
    }

  public:
    TEST_METHOD(boundsAreTheUnitDiscInThePlaneY0) {
      const auto bounding = Disc().getBounding();
      Assert::AreEqual(-1.0f, x(bounding.minimum), L"min x", LINE_INFO());
      Assert::AreEqual(0.0f, y(bounding.minimum), L"min y", LINE_INFO());
      Assert::AreEqual(1.0f, z(bounding.maximum), L"max z", LINE_INFO());
      Assert::AreEqual(ASizeT{1}, Disc().getFaceCount(), L"one face", LINE_INFO());
    }

    TEST_METHOD(hitsFromAboveWithTheUpwardNormal) {
      const Disc disc{};
      FacetIntersection hit{};
      const auto distance =
          disc.findNearestIntersection(rayCast(Float4(0.3f, 2.0f, -0.4f, 1.0f), -OneY<Float4>()), nullptr, hit);
      Assert::AreEqual(2.0f, distance, 1e-6f, L"distance", LINE_INFO());
      Assert::AreEqual(1.0f, y(hit.surfaceNormal), L"the top side's normal", LINE_INFO());
      Assert::AreEqual(0.0f, y(hit.msVertex), L"in the plane", LINE_INFO());
      Assert::IsTrue(hit.node == &disc, L"node", LINE_INFO());
    }

    TEST_METHOD(hitsFromBelowWithTheDownwardNormal) {
      FacetIntersection hit{};
      const auto distance = Disc().findNearestIntersection(
          rayCast(Float4(0.0f, -3.0f, 0.0f, 1.0f), normalize3(Float4(0.2f, 1.0f, 0.0f, 0.0f))), nullptr, hit
      );
      Assert::AreEqual(3.0f * std::sqrt(1.04f), distance, 1e-5f, L"distance", LINE_INFO());
      Assert::AreEqual(-1.0f, y(hit.surfaceNormal), L"the bottom side's normal", LINE_INFO());
    }

    TEST_METHOD(insideATransmissiveObjectTheRaySeesTheFarSide) {
      FacetIntersection hit{};
      Disc().findNearestIntersection(insideRayCast(Float4(0.0f, 1.0f, 0.0f, 1.0f), -OneY<Float4>()), nullptr, hit);
      Assert::AreEqual(-1.0f, y(hit.surfaceNormal), L"a back face", LINE_INFO());
    }

    TEST_METHOD(missesOutsideItsRadiusParallelAndBehind) {
      const Disc disc{};
      FacetIntersection hit{};
      Assert::AreEqual(100.0f, disc.findNearestIntersection(
                                   rayCast(Float4(0.8f, 1.0f, 0.7f, 1.0f), -OneY<Float4>()), nullptr, hit),
                       L"outside", LINE_INFO());
      Assert::AreEqual(100.0f, disc.findNearestIntersection(
                                   rayCast(Float4(-2.0f, 0.5f, 0.0f, 1.0f), OneX<Float4>()), nullptr, hit),
                       L"parallel", LINE_INFO());
      Assert::AreEqual(100.0f, disc.findNearestIntersection(
                                   rayCast(Float4(0.0f, 1.0f, 0.0f, 1.0f), OneY<Float4>()), nullptr, hit),
                       L"behind", LINE_INFO());
      Assert::AreEqual(1.5f, disc.findNearestIntersection(
                                 rayCast(Float4(0.0f, 2.0f, 0.0f, 1.0f), -OneY<Float4>(), 1.5f), nullptr, hit),
                       L"out of reach", LINE_INFO());
    }

    TEST_METHOD(aRayFromTheDiscDoesntMeetItAgain) {
      const Disc disc{};
      FacetIntersection hit{};
      const auto fromDisc = RayCast{
          Ray{Float4(0.0f, 1e-7f, 0.0f, 1.0f), -OneY<Float4>()}, Zero<Float4::VectorBoolType>(),
          Size2(0, reinterpret_cast<ASizeT>(&disc)), 100.0f
      };
      Assert::AreEqual(100.0f, disc.findNearestIntersection(fromDisc, nullptr, hit), L"self-occlusion", LINE_INFO());
    }

    TEST_METHOD(aLongerDirectionScalesTheDistance) {
      FacetIntersection hit{};
      const auto distance =
          Disc().findNearestIntersection(rayCast(Float4(0.0f, 2.0f, 0.0f, 1.0f), -2.0f * OneY<Float4>()), nullptr, hit);
      Assert::AreEqual(1.0f, distance, 1e-6f, L"t along the direction", LINE_INFO());
    }

    TEST_METHOD(textureCoordinatesMapItAsTheBoxsTopAndBottom) {
      const Disc disc{};
      FacetIntersection top{};
      disc.findNearestIntersection(rayCast(Float4(0.5f, 1.0f, -0.5f, 1.0f), -OneY<Float4>()), nullptr, top);
      Assert::AreEqual(0.75f, x(top.texCoords), 1e-6f, L"u along x", LINE_INFO());
      Assert::AreEqual(0.75f, y(top.texCoords), 1e-6f, L"v along -z from above", LINE_INFO());
      FacetIntersection bottom{};
      disc.findNearestIntersection(rayCast(Float4(0.5f, -1.0f, -0.5f, 1.0f), OneY<Float4>()), nullptr, bottom);
      Assert::AreEqual(0.25f, y(bottom.texCoords), 1e-6f, L"v along +z from below", LINE_INFO());
      Assert::AreEqual(1.0f, w(bottom.texCoords), L"w", LINE_INFO());
    }
  };
}
