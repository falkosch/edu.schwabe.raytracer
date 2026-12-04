#include "raytracing_tests.h"

#include <raytracing/geometry/forms/Disc.h>

namespace raytracer::test {
  TEST_CLASS(DiscTest) {
    static RayCast
    rayCast(const Float4 &origin, const Float4 &direction, const Float maxDistance = static_cast<Float>(100)) {
      return RayCast{Ray{origin, direction}, Zero<Float4::VectorBoolType>(), Size2(0, 0), maxDistance};
    }

    // culls front faces only, as a ray inside a transmissive object does
    static RayCast insideRayCast(const Float4 &origin, const Float4 &direction) {
      const auto culling =
          blend<false, true, false, false>(Zero<Float4::VectorBoolType>(), MaskAll<Float4::VectorBoolType>());
      return RayCast{Ray{origin, direction}, culling, Size2(0, 0), static_cast<Float>(100)};
    }

  public:
    TEST_METHOD(boundsAreTheUnitDiscInThePlaneY0) {
      const auto bounding = Disc().getBounding();
      Assert::AreEqual(NegativeOne<Float>(), x(bounding.minimum), L"min x", LINE_INFO());
      Assert::AreEqual(Zero<Float>(), y(bounding.minimum), L"min y", LINE_INFO());
      Assert::AreEqual(One<Float>(), z(bounding.maximum), L"max z", LINE_INFO());
      Assert::AreEqual(ASizeT{1}, Disc().getFaceCount(), L"one face", LINE_INFO());
    }

    TEST_METHOD(hitsFromAboveWithTheUpwardNormal) {
      const Disc disc{};
      FacetIntersection hit{};
      const auto distance = disc.findNearestIntersection(
          rayCast(
              Float4(static_cast<Float>(0.3), Two<Float>(), static_cast<Float>(-0.4), One<Float>()), -OneY<Float4>()
          ),
          nullptr, hit
      );
      Assert::AreEqual(Two<Float>(), distance, static_cast<Float>(1e-6), L"distance", LINE_INFO());
      Assert::AreEqual(One<Float>(), y(hit.surfaceNormal), L"the top side's normal", LINE_INFO());
      Assert::AreEqual(Zero<Float>(), y(hit.msVertex), L"in the plane", LINE_INFO());
      Assert::IsTrue(hit.node == &disc, L"node", LINE_INFO());
    }

    TEST_METHOD(hitsFromBelowWithTheDownwardNormal) {
      FacetIntersection hit{};
      const auto distance = Disc().findNearestIntersection(
          rayCast(
              Float4(Zero<Float>(), static_cast<Float>(-3), Zero<Float>(), One<Float>()),
              normalize3(Float4(static_cast<Float>(0.2), One<Float>(), Zero<Float>(), Zero<Float>()))
          ),
          nullptr, hit
      );
      Assert::AreEqual(
          static_cast<Float>(3) * std::sqrt(static_cast<Float>(1.04)), distance, static_cast<Float>(1e-5), L"distance",
          LINE_INFO()
      );
      Assert::AreEqual(NegativeOne<Float>(), y(hit.surfaceNormal), L"the bottom side's normal", LINE_INFO());
    }

    TEST_METHOD(insideATransmissiveObjectTheRaySeesTheFarSide) {
      FacetIntersection hit{};
      Disc().findNearestIntersection(
          insideRayCast(Float4(Zero<Float>(), One<Float>(), Zero<Float>(), One<Float>()), -OneY<Float4>()), nullptr, hit
      );
      Assert::AreEqual(NegativeOne<Float>(), y(hit.surfaceNormal), L"a back face", LINE_INFO());
    }

    TEST_METHOD(missesOutsideItsRadiusParallelAndBehind) {
      const Disc disc{};
      FacetIntersection hit{};
      Assert::AreEqual(
          static_cast<Float>(100),
          disc.findNearestIntersection(
              rayCast(
                  Float4(static_cast<Float>(0.8), One<Float>(), static_cast<Float>(0.7), One<Float>()), -OneY<Float4>()
              ),
              nullptr, hit
          ),
          L"outside", LINE_INFO()
      );
      Assert::AreEqual(
          static_cast<Float>(100),
          disc.findNearestIntersection(
              rayCast(Float4(NegativeTwo<Float>(), Half<Float>(), Zero<Float>(), One<Float>()), OneX<Float4>()),
              nullptr, hit
          ),
          L"parallel", LINE_INFO()
      );
      Assert::AreEqual(
          static_cast<Float>(100),
          disc.findNearestIntersection(
              rayCast(Float4(Zero<Float>(), One<Float>(), Zero<Float>(), One<Float>()), OneY<Float4>()), nullptr, hit
          ),
          L"behind", LINE_INFO()
      );
      Assert::AreEqual(
          OneHalf<Float>(),
          disc.findNearestIntersection(
              rayCast(
                  Float4(Zero<Float>(), Two<Float>(), Zero<Float>(), One<Float>()), -OneY<Float4>(), OneHalf<Float>()
              ),
              nullptr, hit
          ),
          L"out of reach", LINE_INFO()
      );
    }

    TEST_METHOD(aRayFromTheDiscDoesntMeetItAgain) {
      const Disc disc{};
      FacetIntersection hit{};
      const auto fromDisc = RayCast{
          Ray{Float4(Zero<Float>(), static_cast<Float>(1e-7), Zero<Float>(), One<Float>()), -OneY<Float4>()},
          Zero<Float4::VectorBoolType>(), Size2(0, reinterpret_cast<ASizeT>(&disc)), static_cast<Float>(100)
      };
      Assert::AreEqual(
          static_cast<Float>(100), disc.findNearestIntersection(fromDisc, nullptr, hit), L"self-occlusion", LINE_INFO()
      );
    }

    TEST_METHOD(aLongerDirectionScalesTheDistance) {
      FacetIntersection hit{};
      const auto distance = Disc().findNearestIntersection(
          rayCast(
              Float4(Zero<Float>(), Two<Float>(), Zero<Float>(), One<Float>()), NegativeTwo<Float>() * OneY<Float4>()
          ),
          nullptr, hit
      );
      Assert::AreEqual(One<Float>(), distance, static_cast<Float>(1e-6), L"t along the direction", LINE_INFO());
    }

    TEST_METHOD(textureCoordinatesMapItAsTheBoxsTopAndBottom) {
      const Disc disc{};
      FacetIntersection top{};
      disc.findNearestIntersection(
          rayCast(Float4(Half<Float>(), One<Float>(), -Half<Float>(), One<Float>()), -OneY<Float4>()), nullptr, top
      );
      Assert::AreEqual(static_cast<Float>(0.75), x(top.texCoords), static_cast<Float>(1e-6), L"u along x", LINE_INFO());
      Assert::AreEqual(
          static_cast<Float>(0.75), y(top.texCoords), static_cast<Float>(1e-6), L"v along -z from above", LINE_INFO()
      );
      FacetIntersection bottom{};
      disc.findNearestIntersection(
          rayCast(Float4(Half<Float>(), NegativeOne<Float>(), -Half<Float>(), One<Float>()), OneY<Float4>()), nullptr,
          bottom
      );
      Assert::AreEqual(
          static_cast<Float>(0.25), y(bottom.texCoords), static_cast<Float>(1e-6), L"v along +z from below", LINE_INFO()
      );
      Assert::AreEqual(One<Float>(), w(bottom.texCoords), L"w", LINE_INFO());
    }
  };
}
