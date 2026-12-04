#include "primitives_tests.h"

namespace primitives::test {
  TEST_CLASS(FacetBlockTestTest) {
  public:
    TEST_METHOD(dividesTheLanesDeterminantsByItsDeterminant) {
      // determinants are powers of two, so the divisions are exact however the compiler evaluates them
      const FacetBlockTest test{
          FacetLanes{
              One<Float>(), Two<Float>(), static_cast<Float>(4), static_cast<Float>(8), NegativeTwo<Float>(),
              Half<Float>(), static_cast<Float>(32), static_cast<Float>(16)
          },
          FacetLanes{
              static_cast<Float>(3), static_cast<Float>(6), static_cast<Float>(12), static_cast<Float>(24),
              static_cast<Float>(-6), OneHalf<Float>(), static_cast<Float>(96), static_cast<Float>(48)
          },
          FacetLanes{
              Half<Float>(), Half<Float>(), One<Float>(), Two<Float>(), NegativeOne<Float>(), static_cast<Float>(0.25),
              static_cast<Float>(16), static_cast<Float>(4)
          },
          FacetLanes{
              static_cast<Float>(0.25), One<Float>(), Two<Float>(), static_cast<Float>(4), -Half<Float>(),
              static_cast<Float>(0.125), static_cast<Float>(8), static_cast<Float>(8)
          },
          Zero<unsigned>()
      };
      for (auto lane = Zero<int>(); lane < static_cast<int>(FacetLanes::SIZE); ++lane) {
        const auto determinant = test.determinant[lane];
        const auto result = texCoordsAndDistance(test, lane);
        Assert::AreEqual(test.detU[lane] / determinant, x(result), L"u", LINE_INFO());
        Assert::AreEqual(test.detV[lane] / determinant, y(result), L"v", LINE_INFO());
        Assert::AreEqual(test.detT[lane] / determinant, z(result), L"distance in z", LINE_INFO());
        Assert::AreEqual(test.detT[lane] / determinant, w(result), L"distance in w", LINE_INFO());
      }
    }
  };
}
