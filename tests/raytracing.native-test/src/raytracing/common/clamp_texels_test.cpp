#include "raytracing_tests.h"

#include <raytracing/common/clamp_texels.h>

#include <limits>

namespace raytracer::test {
  TEST_CLASS(ClampTexelsTest) {
  public:
    TEST_METHOD(keepsFiniteTexelsAndClampsTheOthers) {
      // NaN and negative channels to 0, the positive infinity to the largest finite channel of any texel (5)
      constexpr auto Infinite = std::numeric_limits<Float>::infinity();
      constexpr auto NaN = std::numeric_limits<Float>::quiet_NaN();
      HDRImage image(Size2(2, 2));
      image[0] = Float4(NaN, NegativeOne<Float>(), Infinite, -Infinite);
      image[1] = Float4(static_cast<Float>(5), Two<Float>(), Zero<Float>(), Half<Float>());
      image[2] = Float4(Infinite, Infinite, Infinite, One<Float>());
      image[3] = Float4(static_cast<Float>(0.25), static_cast<Float>(4), NaN, Zero<Float>());
      clampTexels(image);
      const auto five = static_cast<Float>(5);
      const auto expect = [&](const ASizeT index, const Float4& expected) {
        Assert::IsTrue(allTrue(image[index] == expected), (L"texel " + std::to_wstring(index)).c_str(), LINE_INFO());
      };
      expect(0, Float4(Zero<Float>(), Zero<Float>(), five, Zero<Float>()));
      expect(1, Float4(five, Two<Float>(), Zero<Float>(), Half<Float>()));
      expect(2, Float4(five, five, five, One<Float>()));
      expect(3, Float4(static_cast<Float>(0.25), static_cast<Float>(4), Zero<Float>(), Zero<Float>()));
    }

    TEST_METHOD(anImageWithoutFiniteTexelsIsBlack) {
      constexpr auto Infinite = std::numeric_limits<Float>::infinity();
      HDRImage image(Size2(1, 2));
      image[0] = Float4(Infinite, Infinite, Infinite, Zero<Float>());
      image[1] = Float4(std::numeric_limits<Float>::quiet_NaN(), Infinite, Zero<Float>(), Zero<Float>());
      clampTexels(image);
      Assert::IsTrue(allTrue(image[0] == Zero<Float4>()), L"overflowed", LINE_INFO());
      Assert::IsTrue(allTrue(image[1] == Zero<Float4>()), L"NaN and overflowed", LINE_INFO());
    }
  };
}
