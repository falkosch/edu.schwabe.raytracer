#include "raytracing_tests.h"

#include <raytracing/shading/SpotGobo.h>

#include <memory>

namespace raytracer::test {
  TEST_CLASS(SpotGoboTest) {
    // A gobo of 3 x 1 grey texels, the last one of a colour
    static SpotGobo gobo(const Float4 &last) {
      auto image = std::make_unique<HDRImage>(Size2(3, 1));
      (*image)[0] = Zero<Float4>();
      (*image)[1] = zeroW(Half<Float4>());
      (*image)[2] = last;
      return SpotGobo(std::move(image));
    }

  public:
    TEST_METHOD(isColoredWhereATexelsChannelsDiffer) {
      Assert::IsFalse(gobo(One<Float4>()).isColored(), L"grey", LINE_INFO());
      // w isn't a channel
      Assert::IsFalse(gobo(zeroW(One<Float4>())).isColored(), L"grey without w", LINE_INFO());
      Assert::IsTrue(
          gobo(Float4(One<Float>(), One<Float>(), static_cast<Float>(0.9), Zero<Float>())).isColored(), L"yellowish",
          LINE_INFO()
      );
    }

    TEST_METHOD(holdsItsImage) {
      Assert::AreEqual(Half<Float>(), x(gobo(One<Float4>()).getImage()[1]), L"its texel", LINE_INFO());
    }
  };
}
