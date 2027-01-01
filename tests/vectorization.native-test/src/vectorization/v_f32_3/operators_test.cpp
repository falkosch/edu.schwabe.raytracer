#include "vectorization_tests.h"

#include <sstream>

namespace vectorization::test {
  TEST_CLASS(v_f32_3_OperatorsTest) {
  public:
    static v_f32_3 a() {
      return v_f32_3(6.0f, -8.0f, 12.0f);
    }

    static v_f32_3 b() {
      return v_f32_3(2.0f, 4.0f, -3.0f);
    }

    static void assertComponents(
        const Float_32 expectedX, const Float_32 expectedY, const Float_32 expectedZ, const v_f32_3 &actual
    ) {
      Assert::AreEqual(expectedX, x(actual), L"X mismatch", LINE_INFO());
      Assert::AreEqual(expectedY, y(actual), L"Y mismatch", LINE_INFO());
      Assert::AreEqual(expectedZ, z(actual), L"Z mismatch", LINE_INFO());
    }

    static void assertMask(const bool expectedX, const bool expectedY, const bool expectedZ, const v_i32_3 &actual) {
      Assert::AreEqual(expectedX ? -1 : 0, x(actual), L"X mismatch", LINE_INFO());
      Assert::AreEqual(expectedY ? -1 : 0, y(actual), L"Y mismatch", LINE_INFO());
      Assert::AreEqual(expectedZ ? -1 : 0, z(actual), L"Z mismatch", LINE_INFO());
    }

    static UInt_32 bits(const Float_32 value) {
      UInt_32 result;
      std::memcpy(&result, &value, sizeof(result));
      return result;
    }

    static Float_32 fromBits(const UInt_32 value) {
      Float_32 result;
      std::memcpy(&result, &value, sizeof(result));
      return result;
    }

    static v_f32_3 ofBits(const UInt_32 x, const UInt_32 y, const UInt_32 z) {
      return v_f32_3(fromBits(x), fromBits(y), fromBits(z));
    }

    static void
    assertBits(const UInt_32 expectedX, const UInt_32 expectedY, const UInt_32 expectedZ, const v_f32_3 &actual) {
      Assert::AreEqual(expectedX, bits(actual[VectorIndices::X]), L"X mismatch", LINE_INFO());
      Assert::AreEqual(expectedY, bits(actual[VectorIndices::Y]), L"Y mismatch", LINE_INFO());
      Assert::AreEqual(expectedZ, bits(actual[VectorIndices::Z]), L"Z mismatch", LINE_INFO());
    }

    TEST_METHOD(negates) {
      assertComponents(-6.0f, 8.0f, -12.0f, -a());
    }

    TEST_METHOD(invertsBits) {
      assertBits(0xFFFFFFF0u, 0x0F0F0F0Fu, 0xFFFFFFFFu, ~ofBits(0x0000000Fu, 0xF0F0F0F0u, 0x00000000u));
    }

    TEST_METHOD(logicalNotMarksZeroComponents) {
      assertMask(true, false, true, !opaque(v_f32_3(0.0f, 1.0f, -0.0f)));
    }

    TEST_METHOD(adds) {
      assertComponents(8.0f, -4.0f, 9.0f, a() + b());
      assertComponents(7.0f, -7.0f, 13.0f, a() + 1.0f);
      assertComponents(7.0f, -7.0f, 13.0f, 1.0f + a());
    }

    TEST_METHOD(subtracts) {
      assertComponents(4.0f, -12.0f, 15.0f, a() - b());
      assertComponents(5.0f, -9.0f, 11.0f, a() - 1.0f);
      assertComponents(-5.0f, 9.0f, -11.0f, 1.0f - a());
    }

    TEST_METHOD(multiplies) {
      assertComponents(12.0f, -32.0f, -36.0f, a() * b());
      assertComponents(12.0f, -16.0f, 24.0f, a() * 2.0f);
      assertComponents(12.0f, -16.0f, 24.0f, 2.0f * a());
    }

    TEST_METHOD(divides) {
      assertComponents(3.0f, -2.0f, -4.0f, a() / b());
      assertComponents(3.0f, -4.0f, 6.0f, a() / 2.0f);
      assertComponents(4.0f, -3.0f, 2.0f, 24.0f / a());
    }

    TEST_METHOD(computesModulo) {
      const v_f32_3 dividend{5.5f, 7.0f, 10.5f};
      const v_f32_3 divisor{2.0f, 3.0f, 4.0f};
      assertComponents(1.5f, 1.0f, 2.5f, dividend % divisor);
    }

    TEST_METHOD(combinesBits) {
      const auto p = ofBits(0x0000FFFFu, 0xF0F0F0F0u, 0x12345678u);
      const auto q = ofBits(0x00FFFF00u, 0x0FF00FF0u, 0xFFFFFFFFu);
      assertBits(0x0000FF00u, 0x00F000F0u, 0x12345678u, p & q);
      assertBits(0x00FFFFFFu, 0xFFF0FFF0u, 0xFFFFFFFFu, p | q);
      assertBits(0x00FF00FFu, 0xFF00FF00u, 0xEDCBA987u, p ^ q);
    }

    TEST_METHOD(shiftsBits) {
      const auto p = ofBits(0x00000001u, 0x000000F0u, 0x80000000u);
      assertBits(0x00000010u, 0x00000F00u, 0x00000000u, p << 4);
      assertBits(0x00000010u, 0x00000F00u, 0x00000000u, p << 4u);
      assertBits(0x00000000u, 0x0000000Fu, 0x08000000u, p >> 4);
      assertBits(0x00000000u, 0x0000000Fu, 0x08000000u, p >> 4u);
    }

    TEST_METHOD(compoundAssignmentsMatchTheBinaryOperators) {
      auto sum = a();
      sum += b();
      assertComponents(8.0f, -4.0f, 9.0f, sum);

      auto difference = a();
      difference -= b();
      assertComponents(4.0f, -12.0f, 15.0f, difference);

      auto product = a();
      product *= b();
      assertComponents(12.0f, -32.0f, -36.0f, product);

      auto quotient = a();
      quotient /= b();
      assertComponents(3.0f, -2.0f, -4.0f, quotient);

      v_f32_3 remainder{5.5f, 7.0f, 10.5f};
      remainder %= v_f32_3(2.0f, 3.0f, 4.0f);
      assertComponents(1.5f, 1.0f, 2.5f, remainder);

      auto anded = ofBits(0x0000FFFFu, 0xF0F0F0F0u, 0x12345678u);
      anded &= ofBits(0x00FFFF00u, 0x0FF00FF0u, 0xFFFFFFFFu);
      assertBits(0x0000FF00u, 0x00F000F0u, 0x12345678u, anded);

      auto ored = ofBits(0x0000FFFFu, 0xF0F0F0F0u, 0x12345678u);
      ored |= ofBits(0x00FFFF00u, 0x0FF00FF0u, 0xFFFFFFFFu);
      assertBits(0x00FFFFFFu, 0xFFF0FFF0u, 0xFFFFFFFFu, ored);

      auto xored = ofBits(0x0000FFFFu, 0xF0F0F0F0u, 0x12345678u);
      xored ^= ofBits(0x00FFFF00u, 0x0FF00FF0u, 0xFFFFFFFFu);
      assertBits(0x00FF00FFu, 0xFF00FF00u, 0xEDCBA987u, xored);

      auto shifted = ofBits(0x00000001u, 0x000000F0u, 0x80000000u);
      shifted <<= 4;
      assertBits(0x00000010u, 0x00000F00u, 0x00000000u, shifted);
      shifted >>= 4;
      assertBits(0x00000001u, 0x000000F0u, 0x00000000u, shifted);
    }

    TEST_METHOD(compares) {
      const v_f32_3 left{1.0f, 2.0f, 3.0f};
      const v_f32_3 right{2.0f, 2.0f, 1.0f};
      assertMask(true, false, false, left < right);
      assertMask(false, false, true, left > right);
      assertMask(true, true, false, left <= right);
      assertMask(false, true, true, left >= right);
      assertMask(false, true, false, left == right);
      assertMask(true, false, true, left != right);
    }

    TEST_METHOD(equalityOfVectorsEvaluatesOverThreeLanes) {
      const v_f32_3 left{_mm_set_ps(7.0f, 3.0f, 2.0f, 1.0f)};
      const v_f32_3 right{_mm_set_ps(8.0f, 3.0f, 2.0f, 1.0f)};
      Assert::IsTrue(allTrue(left == right), L"the fourth lanes differ, the vectors do not", LINE_INFO());
      Assert::IsFalse(anyTrue(left != right), L"the fourth lanes differ, the vectors do not", LINE_INFO());
    }

    TEST_METHOD(streamsThreeComponents) {
      std::ostringstream stream;
      stream << v_f32_3(1.0f, 2.5f, -3.0f);
      Assert::AreEqual(std::string("{1, 2.5, -3}"), stream.str());
    }
  };
}
