#include "raytracing_tests.h"

#include <raytracing/geometry/forms/ConvexCrossing.h>

namespace raytracer::test {
  TEST_CLASS(ConvexCrossingTest) {
    static constexpr ASizeT Id = 7;

    static RayCast
    rayCast(const Int orientation = 0, const Float maxDistance = 100.0f, const ASizeT originId = ASizeT{0}) {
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
      assertCrossing(2.0f, ConvexCrossing::Entry, rayCast(), 2.0f, 5.0f, L"both seen");
      assertCrossing(5.0f, ConvexCrossing::Exit, rayCast(), -2.0f, 5.0f, L"from inside");
      assertMiss(rayCast(), -5.0f, -2.0f, L"behind");
      assertMiss(rayCast(), 5.0f, 2.0f, L"an empty span");
    }

    TEST_METHOD(culledFacesAreLeftOut) {
      assertCrossing(2.0f, ConvexCrossing::Entry, rayCast(-1), 2.0f, 5.0f, L"back faces culled");
      assertCrossing(5.0f, ConvexCrossing::Exit, rayCast(1), 2.0f, 5.0f, L"front faces culled");
      assertMiss(rayCast(-1), -2.0f, 5.0f, L"from inside without back faces");
    }

    TEST_METHOD(crossingsOutOfReachAreLeftOut) {
      assertMiss(rayCast(0, 1.5f), 2.0f, 5.0f, L"both beyond it");
      assertMiss(rayCast(1, 3.0f), 2.0f, 5.0f, L"the exit beyond it");
      // the far point of an unlimited ray can give such a reach in an object's space
      const auto unlimited = rayCast(0, std::numeric_limits<Float>::quiet_NaN());
      assertCrossing(2.0f, ConvexCrossing::Entry, unlimited, 2.0f, 5.0f, L"unlimited");
    }

    TEST_METHOD(aRayFromTheSolidLeavesItsOwnCrossingOut) {
      // the start's rounding moves its own crossing to either side of it
      for (const auto own : {-1e-6f, 0.0f, 1e-6f}) {
        assertCrossing(5.0f, ConvexCrossing::Exit, rayCast(0, 100.0f, Id), own, 5.0f, L"into the solid");
        assertMiss(rayCast(0, 100.0f, Id), -5.0f, own, L"away from it");
      }
      assertCrossing(1e-6f, ConvexCrossing::Entry, rayCast(), 1e-6f, 5.0f, L"of another object");
    }
  };
}
