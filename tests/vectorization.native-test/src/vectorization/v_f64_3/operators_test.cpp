#include "vectorization_tests.h"

#include <sstream>

namespace vectorization::test {
  TEST_CLASS(v_f64_3_OperatorsTest) {
  public:
    static v_f64_3 a() {
      return v_f64_3(6.0, -8.0, 12.0);
    }

    static v_f64_3 b() {
      return v_f64_3(2.0, 4.0, -3.0);
    }

    static void assertComponents(
        const Float_64 expectedX, const Float_64 expectedY, const Float_64 expectedZ, const v_f64_3 &actual
    ) {
      Assert::AreEqual(expectedX, x(actual), L"X mismatch", LINE_INFO());
      Assert::AreEqual(expectedY, y(actual), L"Y mismatch", LINE_INFO());
      Assert::AreEqual(expectedZ, z(actual), L"Z mismatch", LINE_INFO());
    }

    static void assertMask(const bool expectedX, const bool expectedY, const bool expectedZ, const v_i64_3 &actual) {
      Assert::AreEqual(expectedX ? Int_64{-1} : Int_64{0}, x(actual), L"X mismatch", LINE_INFO());
      Assert::AreEqual(expectedY ? Int_64{-1} : Int_64{0}, y(actual), L"Y mismatch", LINE_INFO());
      Assert::AreEqual(expectedZ ? Int_64{-1} : Int_64{0}, z(actual), L"Z mismatch", LINE_INFO());
    }

    static UInt_64 bits(const Float_64 value) {
      UInt_64 result;
      std::memcpy(&result, &value, sizeof(result));
      return result;
    }

    static Float_64 fromBits(const UInt_64 value) {
      Float_64 result;
      std::memcpy(&result, &value, sizeof(result));
      return result;
    }

    static v_f64_3 ofBits(const UInt_64 x, const UInt_64 y, const UInt_64 z) {
      return v_f64_3(fromBits(x), fromBits(y), fromBits(z));
    }

    static void
    assertBits(const UInt_64 expectedX, const UInt_64 expectedY, const UInt_64 expectedZ, const v_f64_3 &actual) {
      Assert::AreEqual(expectedX, bits(actual[VectorIndices::X]), L"X mismatch", LINE_INFO());
      Assert::AreEqual(expectedY, bits(actual[VectorIndices::Y]), L"Y mismatch", LINE_INFO());
      Assert::AreEqual(expectedZ, bits(actual[VectorIndices::Z]), L"Z mismatch", LINE_INFO());
    }

    TEST_METHOD(negates) { assertComponents(-6.0, 8.0, -12.0, -a()); }

    TEST_METHOD(invertsBits) {
      assertBits(
          0xFFFFFFFFFFFFFFF0u, 0x0F0F0F0F0F0F0F0Fu, 0xFFFFFFFFFFFFFFFFu,
          ~ofBits(0x000000000000000Fu, 0xF0F0F0F0F0F0F0F0u, 0x0000000000000000u)
      );
    }

    TEST_METHOD(logicalNotMarksZeroComponents) {
      assertMask(true, false, true, !opaque(v_f64_3(0.0, 1.0, -0.0)));
    }

    TEST_METHOD(adds) {
      assertComponents(8.0, -4.0, 9.0, a() + b());
      assertComponents(7.0, -7.0, 13.0, a() + 1.0);
      assertComponents(7.0, -7.0, 13.0, 1.0 + a());
    }

    TEST_METHOD(subtracts) {
      assertComponents(4.0, -12.0, 15.0, a() - b());
      assertComponents(5.0, -9.0, 11.0, a() - 1.0);
      assertComponents(-5.0, 9.0, -11.0, 1.0 - a());
    }

    TEST_METHOD(multiplies) {
      assertComponents(12.0, -32.0, -36.0, a() * b());
      assertComponents(12.0, -16.0, 24.0, a() * 2.0);
      assertComponents(12.0, -16.0, 24.0, 2.0 * a());
    }

    TEST_METHOD(divides) {
      assertComponents(3.0, -2.0, -4.0, a() / b());
      assertComponents(3.0, -4.0, 6.0, a() / 2.0);
      assertComponents(4.0, -3.0, 2.0, 24.0 / a());
    }

    TEST_METHOD(computesModulo) {
      const v_f64_3 dividend{5.5, 7.0, 10.5};
      const v_f64_3 divisor{2.0, 3.0, 4.0};
      assertComponents(1.5, 1.0, 2.5, dividend % divisor);
    }

    TEST_METHOD(combinesBits) {
      const auto p = ofBits(0x00000000FFFFFFFFu, 0xF0F0F0F0F0F0F0F0u, 0x123456789ABCDEF0u);
      const auto q = ofBits(0x0000FFFFFFFF0000u, 0x0FF00FF00FF00FF0u, 0xFFFFFFFFFFFFFFFFu);
      assertBits(0x00000000FFFF0000u, 0x00F000F000F000F0u, 0x123456789ABCDEF0u, p & q);
      assertBits(0x0000FFFFFFFFFFFFu, 0xFFF0FFF0FFF0FFF0u, 0xFFFFFFFFFFFFFFFFu, p | q);
      assertBits(0x0000FFFF0000FFFFu, 0xFF00FF00FF00FF00u, 0xEDCBA9876543210Fu, p ^ q);
    }

    TEST_METHOD(shiftsBits) {
      const auto p = ofBits(0x0000000000000001u, 0x00000000000000F0u, 0x8000000000000000u);
      assertBits(0x0000000000000010u, 0x0000000000000F00u, 0x0000000000000000u, p << 4);
      assertBits(0x0000000000000010u, 0x0000000000000F00u, 0x0000000000000000u, p << 4u);
      assertBits(0x0000000000000000u, 0x000000000000000Fu, 0x0800000000000000u, p >> 4);
      assertBits(0x0000000000000000u, 0x000000000000000Fu, 0x0800000000000000u, p >> 4u);
    }

    TEST_METHOD(compoundAssignmentsMatchTheBinaryOperators) {
      auto sum = a();
      sum += b();
      assertComponents(8.0, -4.0, 9.0, sum);

      auto difference = a();
      difference -= b();
      assertComponents(4.0, -12.0, 15.0, difference);

      auto product = a();
      product *= b();
      assertComponents(12.0, -32.0, -36.0, product);

      auto quotient = a();
      quotient /= b();
      assertComponents(3.0, -2.0, -4.0, quotient);

      v_f64_3 remainder{5.5, 7.0, 10.5};
      remainder %= v_f64_3(2.0, 3.0, 4.0);
      assertComponents(1.5, 1.0, 2.5, remainder);

      auto anded = ofBits(0x00000000FFFFFFFFu, 0xF0F0F0F0F0F0F0F0u, 0x123456789ABCDEF0u);
      anded &= ofBits(0x0000FFFFFFFF0000u, 0x0FF00FF00FF00FF0u, 0xFFFFFFFFFFFFFFFFu);
      assertBits(0x00000000FFFF0000u, 0x00F000F000F000F0u, 0x123456789ABCDEF0u, anded);

      auto ored = ofBits(0x00000000FFFFFFFFu, 0xF0F0F0F0F0F0F0F0u, 0x123456789ABCDEF0u);
      ored |= ofBits(0x0000FFFFFFFF0000u, 0x0FF00FF00FF00FF0u, 0xFFFFFFFFFFFFFFFFu);
      assertBits(0x0000FFFFFFFFFFFFu, 0xFFF0FFF0FFF0FFF0u, 0xFFFFFFFFFFFFFFFFu, ored);

      auto xored = ofBits(0x00000000FFFFFFFFu, 0xF0F0F0F0F0F0F0F0u, 0x123456789ABCDEF0u);
      xored ^= ofBits(0x0000FFFFFFFF0000u, 0x0FF00FF00FF00FF0u, 0xFFFFFFFFFFFFFFFFu);
      assertBits(0x0000FFFF0000FFFFu, 0xFF00FF00FF00FF00u, 0xEDCBA9876543210Fu, xored);

      auto shifted = ofBits(0x0000000000000001u, 0x00000000000000F0u, 0x8000000000000000u);
      shifted <<= 4;
      assertBits(0x0000000000000010u, 0x0000000000000F00u, 0x0000000000000000u, shifted);
      shifted >>= 4;
      assertBits(0x0000000000000001u, 0x00000000000000F0u, 0x0000000000000000u, shifted);
    }

    TEST_METHOD(compares) {
      const v_f64_3 left{1.0, 2.0, 3.0};
      const v_f64_3 right{2.0, 2.0, 1.0};
      assertMask(true, false, false, left < right);
      assertMask(false, false, true, left > right);
      assertMask(true, true, false, left <= right);
      assertMask(false, true, true, left >= right);
      assertMask(false, true, false, left == right);
      assertMask(true, false, true, left != right);
    }

    TEST_METHOD(equalityOfVectorsEvaluatesOverThreeLanes) {
      const v_f64_3 left{v_f64_4(1.0, 2.0, 3.0, 7.0).components};
      const v_f64_3 right{v_f64_4(1.0, 2.0, 3.0, 8.0).components};
      Assert::IsTrue(allTrue(left == right), L"the fourth lanes differ, the vectors do not", LINE_INFO());
      Assert::IsFalse(anyTrue(left != right), L"the fourth lanes differ, the vectors do not", LINE_INFO());
    }

    TEST_METHOD(streamsThreeComponents) {
      std::ostringstream stream;
      stream << v_f64_3(1.0, 2.5, -3.0);
      Assert::AreEqual(std::string("{1, 2.5, -3}"), stream.str());
    }
  };
}
