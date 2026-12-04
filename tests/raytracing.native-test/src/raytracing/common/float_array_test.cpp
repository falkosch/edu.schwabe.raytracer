#include "raytracing_tests.h"

#include <raytracing/common/float_array.h>

#include <type_traits>

namespace raytracer::test {
  TEST_CLASS(FloatArrayTest) {
  public:
    TEST_METHOD(theValuesAreTheDecimalsInTheAliasPrecision) {
      constexpr auto values = floatArray({0.02, -1.5, 3});
      static_assert(std::is_same_v<decltype(values), const std::array<Float, 3>>);
      static_assert(values[0] == static_cast<Float>(0.02));
      Assert::AreEqual(static_cast<Float>(0.02), values[0], L"a decimal", LINE_INFO());
      Assert::AreEqual(-OneHalf<Float>(), values[1], L"a negative value", LINE_INFO());
      Assert::AreEqual(static_cast<Float>(3), values[2], L"an integer", LINE_INFO());
    }
  };
}
