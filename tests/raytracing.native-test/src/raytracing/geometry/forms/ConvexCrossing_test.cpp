#include "raytracing_tests.h"

#include <raytracing/common/float_array.h>
#include <raytracing/geometry/forms/ConvexCrossing.h>

namespace raytracer::test {
  TEST_CLASS(ConvexCrossingTest) {
    static constexpr ASizeT Id = 7;

    static RayCast rayCast(
        const Int orientation = 0, const Float maxDistance = static_cast<Float>(100), const ASizeT originId = ASizeT{0}
    ) {
      const auto culling =
          orientation == 0 ? Zero<Float4::VectorBoolType>() : cullingOrientationToMask(orientation);
      return RayCast{Ray{OneW<Float4>(), OneX<Float4>()}, culling, Size2(0, originId), maxDistance};
    }

    static void assertCrossing(
        const Float distance, const ASizeT side, const RayCast &rayCast, const Float entry, const Float exit,
        const wchar_t *message
    ) {
      const auto crossing = seenCrossing(rayCast, Float4(entry, exit), Id);
      Assert::AreEqual(distance, crossing.distance, message, LINE_INFO());
      Assert::AreEqual(side, crossing.side, message, LINE_INFO());
    }

    static void assertMiss(const RayCast &rayCast, const Float entry, const Float exit, const wchar_t *message) {
      Assert::AreEqual(
          rayCast.maxDistance, seenCrossing(rayCast, Float4(entry, exit), Id).distance, message, LINE_INFO()
      );
    }

  public:
    TEST_METHOD(theEntryComesBeforeTheExit) {
      assertCrossing(Two<Float>(), ConvexCrossing::Entry, rayCast(), Two<Float>(), static_cast<Float>(5), L"both seen");
      assertCrossing(
          static_cast<Float>(5), ConvexCrossing::Exit, rayCast(), NegativeTwo<Float>(), static_cast<Float>(5),
          L"from inside"
      );
      assertMiss(rayCast(), static_cast<Float>(-5), NegativeTwo<Float>(), L"behind");
      assertMiss(rayCast(), static_cast<Float>(5), Two<Float>(), L"an empty span");
    }

    TEST_METHOD(culledFacesAreLeftOut) {
      assertCrossing(
          Two<Float>(), ConvexCrossing::Entry, rayCast(-1), Two<Float>(), static_cast<Float>(5), L"back faces culled"
      );
      assertCrossing(
          static_cast<Float>(5), ConvexCrossing::Exit, rayCast(1), Two<Float>(), static_cast<Float>(5),
          L"front faces culled"
      );
      assertMiss(rayCast(-1), NegativeTwo<Float>(), static_cast<Float>(5), L"from inside without back faces");
    }

    TEST_METHOD(crossingsOutOfReachAreLeftOut) {
      assertMiss(rayCast(0, OneHalf<Float>()), Two<Float>(), static_cast<Float>(5), L"both beyond it");
      assertMiss(rayCast(1, static_cast<Float>(3)), Two<Float>(), static_cast<Float>(5), L"the exit beyond it");
      // the far point of an unlimited ray can give such a reach in an object's space
      const auto unlimited = rayCast(0, std::numeric_limits<Float>::quiet_NaN());
      assertCrossing(Two<Float>(), ConvexCrossing::Entry, unlimited, Two<Float>(), static_cast<Float>(5), L"unlimited");
    }

    TEST_METHOD(aRayFromTheSolidLeavesItsOwnCrossingOut) {
      // the start's rounding moves its own crossing to either side of it
      for (const auto own : floatArray({-1e-6, 0.0, 1e-6})) {
        assertCrossing(
            static_cast<Float>(5), ConvexCrossing::Exit, rayCast(0, static_cast<Float>(100), Id), own,
            static_cast<Float>(5), L"into the solid"
        );
        assertMiss(rayCast(0, static_cast<Float>(100), Id), static_cast<Float>(-5), own, L"away from it");
      }
      assertCrossing(
          static_cast<Float>(1e-6), ConvexCrossing::Entry, rayCast(), static_cast<Float>(1e-6), static_cast<Float>(5),
          L"of another object"
      );
    }
  };
}
