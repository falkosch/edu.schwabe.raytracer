#include "raytracing_tests.h"

#include <raytracing/shading/color/color_matrix.h>

namespace raytracer::test {
  TEST_CLASS(ColorMatrixTest) {
  public:
    TEST_METHOD(theCoefficientsAreTheRows) {
      const auto matrix = color::colorMatrix({0.1, 0.2, 0.3, 0.4, 0.5, 0.6, 0.7, 0.8, 0.9});
      assertColumn(matrix * OneX<Float4>(), 0.1, 0.4, 0.7, 0.0);
      assertColumn(matrix * OneY<Float4>(), 0.2, 0.5, 0.8, 0.0);
      assertColumn(matrix * OneZ<Float4>(), 0.3, 0.6, 0.9, 0.0);
    }

    TEST_METHOD(theFourthComponentIsKept) {
      const auto matrix = color::colorMatrix({0.1, 0.2, 0.3, 0.4, 0.5, 0.6, 0.7, 0.8, 0.9});
      assertColumn(matrix * OneW<Float4>(), 0.0, 0.0, 0.0, 1.0);
    }

  private:
    static void assertColumn(
        const Float4 &column, const Float_64 first, const Float_64 second, const Float_64 third, const Float_64 fourth
    ) {
      Assert::AreEqual(static_cast<Float>(first), x(column), L"first row", LINE_INFO());
      Assert::AreEqual(static_cast<Float>(second), y(column), L"second row", LINE_INFO());
      Assert::AreEqual(static_cast<Float>(third), z(column), L"third row", LINE_INFO());
      Assert::AreEqual(static_cast<Float>(fourth), w(column), L"fourth row", LINE_INFO());
    }
  };
}
