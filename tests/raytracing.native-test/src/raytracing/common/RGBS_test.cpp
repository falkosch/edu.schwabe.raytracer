#include "raytracing_tests.h"

#include <raytracing/common/RGBS.h>

namespace raytracer::test {
  TEST_CLASS(RGBSTest) {
  public:
    TEST_METHOD(sizeMatchesFloat4) {
      Assert::AreEqual(sizeof(Float4), sizeof(RGBS), L"RGBS must have same size as Float4", LINE_INFO());
    }

    TEST_METHOD(defaultConstructsToZero) {
      const RGBS c{};
      Assert::AreEqual(Zero<Float>(), x(c.value), L"r", LINE_INFO());
      Assert::AreEqual(Zero<Float>(), y(c.value), L"g", LINE_INFO());
      Assert::AreEqual(Zero<Float>(), z(c.value), L"b", LINE_INFO());
      Assert::AreEqual(Zero<Float>(), w(c.value), L"w", LINE_INFO());
    }

    TEST_METHOD(constructsFromComponents) {
      const RGBS c(One<Float>(), Two<Float>(), static_cast<Float>(3));
      Assert::AreEqual(One<Float>(), x(c.value), L"r", LINE_INFO());
      Assert::AreEqual(Two<Float>(), y(c.value), L"g", LINE_INFO());
      Assert::AreEqual(static_cast<Float>(3), z(c.value), L"b", LINE_INFO());
      Assert::AreEqual(Zero<Float>(), w(c.value), L"w is zero", LINE_INFO());
    }

    TEST_METHOD(implicitConversionFromFloat4) {
      const Float4 v(One<Float>(), Two<Float>(), static_cast<Float>(3), static_cast<Float>(4));
      const RGBS c = v;
      Assert::AreEqual(One<Float>(), x(c.value), L"r", LINE_INFO());
      Assert::AreEqual(static_cast<Float>(4), w(c.value), L"w", LINE_INFO());
    }

    TEST_METHOD(explicitConversionToFloat4ViaValue) {
      const RGBS c(One<Float>(), Two<Float>(), static_cast<Float>(3));
      const Float4 v = c.value;
      Assert::AreEqual(One<Float>(), x(v), L"r", LINE_INFO());
      Assert::AreEqual(Zero<Float>(), w(v), L"w", LINE_INFO());
    }

    TEST_METHOD(zeroIsBlack) {
      const auto c = Zero<RGBS>();
      Assert::IsTrue(allTrue(c.value == Zero<Float4>()), L"black is zero", LINE_INFO());
    }

    TEST_METHOD(oneIsWhiteWithoutW) {
      const auto c = One<RGBS>();
      Assert::AreEqual(One<Float>(), x(c.value), L"r", LINE_INFO());
      Assert::AreEqual(One<Float>(), y(c.value), L"g", LINE_INFO());
      Assert::AreEqual(One<Float>(), z(c.value), L"b", LINE_INFO());
      Assert::AreEqual(Zero<Float>(), w(c.value), L"w", LINE_INFO());
    }

    TEST_METHOD(halfIsGreyWithoutW) {
      const auto c = Half<RGBS>();
      Assert::AreEqual(Half<Float>(), x(c.value), L"r", LINE_INFO());
      Assert::AreEqual(Half<Float>(), y(c.value), L"g", LINE_INFO());
      Assert::AreEqual(Half<Float>(), z(c.value), L"b", LINE_INFO());
      Assert::AreEqual(Zero<Float>(), w(c.value), L"w", LINE_INFO());
    }

    TEST_METHOD(rgbZeroesW) {
      const RGBS c{Float4{One<Float>(), Two<Float>(), static_cast<Float>(3), static_cast<Float>(4)}};
      const Float4 rgb = c.rgb();
      Assert::AreEqual(One<Float>(), x(rgb), L"r", LINE_INFO());
      Assert::AreEqual(Two<Float>(), y(rgb), L"g", LINE_INFO());
      Assert::AreEqual(static_cast<Float>(3), z(rgb), L"b", LINE_INFO());
      Assert::AreEqual(Zero<Float>(), w(rgb), L"w zeroed", LINE_INFO());
    }

    TEST_METHOD(addition) {
      const RGBS a(One<Float>(), Two<Float>(), static_cast<Float>(3));
      const RGBS b(static_cast<Float>(4), static_cast<Float>(5), static_cast<Float>(6));
      const RGBS c = a + b;
      Assert::AreEqual(static_cast<Float>(5), x(c.value), L"r", LINE_INFO());
      Assert::AreEqual(static_cast<Float>(7), y(c.value), L"g", LINE_INFO());
      Assert::AreEqual(static_cast<Float>(9), z(c.value), L"b", LINE_INFO());
      Assert::AreEqual(Zero<Float>(), w(c.value), L"w", LINE_INFO());
    }

    TEST_METHOD(subtraction) {
      const RGBS a(static_cast<Float>(5), static_cast<Float>(7), static_cast<Float>(9));
      const RGBS b(One<Float>(), Two<Float>(), static_cast<Float>(3));
      const RGBS c = a - b;
      Assert::AreEqual(static_cast<Float>(4), x(c.value), L"r", LINE_INFO());
      Assert::AreEqual(static_cast<Float>(5), y(c.value), L"g", LINE_INFO());
      Assert::AreEqual(static_cast<Float>(6), z(c.value), L"b", LINE_INFO());
    }

    TEST_METHOD(elementWiseMultiplication) {
      const RGBS a(Two<Float>(), static_cast<Float>(3), static_cast<Float>(4));
      const RGBS b(static_cast<Float>(3), Two<Float>(), One<Float>());
      const RGBS c = a * b;
      Assert::AreEqual(static_cast<Float>(6), x(c.value), L"r", LINE_INFO());
      Assert::AreEqual(static_cast<Float>(6), y(c.value), L"g", LINE_INFO());
      Assert::AreEqual(static_cast<Float>(4), z(c.value), L"b", LINE_INFO());
    }

    TEST_METHOD(scalarMultiplication) {
      const RGBS a(One<Float>(), Two<Float>(), static_cast<Float>(3));
      const RGBS c = a * Two<Float>();
      Assert::AreEqual(Two<Float>(), x(c.value), L"r", LINE_INFO());
      Assert::AreEqual(static_cast<Float>(4), y(c.value), L"g", LINE_INFO());
      Assert::AreEqual(static_cast<Float>(6), z(c.value), L"b", LINE_INFO());
    }

    TEST_METHOD(scalarMultiplicationCommutative) {
      const RGBS a(One<Float>(), Two<Float>(), static_cast<Float>(3));
      const RGBS c = Two<Float>() * a;
      Assert::AreEqual(Two<Float>(), x(c.value), L"r", LINE_INFO());
    }

    TEST_METHOD(addAssign) {
      RGBS a(One<Float>(), Two<Float>(), static_cast<Float>(3));
      a += RGBS(static_cast<Float>(4), static_cast<Float>(5), static_cast<Float>(6));
      Assert::AreEqual(static_cast<Float>(5), x(a.value), L"r", LINE_INFO());
    }

    TEST_METHOD(subtractAssign) {
      RGBS a(static_cast<Float>(5), static_cast<Float>(7), static_cast<Float>(9));
      a -= RGBS(One<Float>(), Two<Float>(), static_cast<Float>(3));
      Assert::AreEqual(static_cast<Float>(4), x(a.value), L"r", LINE_INFO());
    }

    TEST_METHOD(multiplyAssign) {
      RGBS a(Two<Float>(), static_cast<Float>(3), static_cast<Float>(4));
      a *= RGBS(static_cast<Float>(3), Two<Float>(), One<Float>());
      Assert::AreEqual(static_cast<Float>(6), x(a.value), L"r", LINE_INFO());
    }

    TEST_METHOD(scalarMultiplyAssign) {
      RGBS a(One<Float>(), Two<Float>(), static_cast<Float>(3));
      a *= Half<Float>();
      Assert::AreEqual(Half<Float>(), x(a.value), L"r", LINE_INFO());
    }

    TEST_METHOD(equalityTrue) {
      const RGBS a(One<Float>(), Two<Float>(), static_cast<Float>(3));
      const RGBS b(One<Float>(), Two<Float>(), static_cast<Float>(3));
      Assert::IsTrue(a == b, L"equal", LINE_INFO());
      Assert::IsFalse(a != b, L"not unequal", LINE_INFO());
    }

    TEST_METHOD(equalityFalse) {
      const RGBS a(One<Float>(), Two<Float>(), static_cast<Float>(3));
      const RGBS b{Float4{One<Float>(), Two<Float>(), static_cast<Float>(3), static_cast<Float>(5)}};
      Assert::IsFalse(a == b, L"not equal", LINE_INFO());
      Assert::IsTrue(a != b, L"unequal", LINE_INFO());
    }

    TEST_METHOD(implicitConversionInBinaryOp) {
      const RGBS a(One<Float>(), Two<Float>(), static_cast<Float>(3));
      const Float4 v(static_cast<Float>(4), static_cast<Float>(5), static_cast<Float>(6), Zero<Float>());
      const RGBS c = a + v;
      Assert::AreEqual(static_cast<Float>(5), x(c.value), L"r", LINE_INFO());
      Assert::AreEqual(static_cast<Float>(7), y(c.value), L"g", LINE_INFO());
      Assert::AreEqual(static_cast<Float>(9), z(c.value), L"b", LINE_INFO());
    }

    TEST_METHOD(division) {
      const RGBS a(static_cast<Float>(6), static_cast<Float>(8), static_cast<Float>(9));
      const RGBS b(Two<Float>(), static_cast<Float>(4), static_cast<Float>(3));
      const RGBS c = a / b;
      Assert::AreEqual(static_cast<Float>(3), x(c.value), L"r", LINE_INFO());
      Assert::AreEqual(Two<Float>(), y(c.value), L"g", LINE_INFO());
      Assert::AreEqual(static_cast<Float>(3), z(c.value), L"b", LINE_INFO());
    }

    TEST_METHOD(divideAssign) {
      RGBS a(static_cast<Float>(6), static_cast<Float>(8), static_cast<Float>(9));
      a /= RGBS(Two<Float>(), static_cast<Float>(4), static_cast<Float>(3));
      Assert::AreEqual(static_cast<Float>(3), x(a.value), L"r", LINE_INFO());
    }
  };
}
