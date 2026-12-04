#include "primitives_tests.h"

namespace primitives::test {
  TEST_CLASS(FacetBlockRayTest) {
  public:
    TEST_METHOD(broadcastsEachComponentToAllLanes) {
      const Ray ray{
          Float4{One<Float>(), NegativeTwo<Float>(), static_cast<Float>(3), One<Float>()},
          Float4{Zero<Float>(), static_cast<Float>(0.6), static_cast<Float>(-0.8), Zero<Float>()}
      };
      const FacetBlockRay blockRay{ray};
      for (auto c = Zero<int>(); c < 4; ++c) {
        for (auto lane = Zero<int>(); lane < static_cast<int>(FacetLanes::SIZE); ++lane) {
          Assert::AreEqual(ray.origin[c], blockRay.origin[c][lane], L"origin component in every lane", LINE_INFO());
          Assert::AreEqual(
              ray.direction[c], blockRay.direction[c][lane], L"direction component in every lane", LINE_INFO()
          );
        }
      }
    }
  };
}
