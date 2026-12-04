#include "vectorization_tests.h"

#include <bit>
#include <sstream>
#include <string>

namespace vectorization::test {
  TEST_CLASS(v_f32_2_OperatorsTest) {
  public:
    static constexpr Float_32 Tolerance = 1e-5f;

    static void assertComponents(
        const Float_32 expectedX, const Float_32 expectedY, const v_f32_2 &actual, const Float_32 tolerance = 0.0f,
        const wchar_t *message = L"components"
    ) {
      Assert::AreEqual(expectedX, x(actual), tolerance, message, LINE_INFO());
      Assert::AreEqual(expectedY, y(actual), tolerance, message, LINE_INFO());
    }

    // x and y with the given upper lanes of the register, which no function may let into a result
    static v_f32_2 withUpper(const Float_32 x, const Float_32 y, const Float_32 z, const Float_32 w) {
      return v_f32_2(_mm_set_ps(w, z, y, x));
    }

    static v_f32_2 withNaNAbove(const Float_32 x, const Float_32 y) {
      return withUpper(x, y, NotANumber<Float_32>(), NotANumber<Float_32>());
    }

    static UInt_32 bits(const Float_32 value) {
      return std::bit_cast<UInt_32>(value);
    }

    TEST_METHOD(computesTheArithmeticOperators) {
      const auto a = withNaNAbove(1.0f, 6.0f);
      const v_f32_2 b{4.0f, 2.0f};
      assertComponents(-1.0f, -6.0f, -a, 0.0f, L"negate");
      assertComponents(5.0f, 8.0f, a + b, 0.0f, L"+");
      assertComponents(3.0f, 8.0f, a + 2.0f, 0.0f, L"+ scalar");
      assertComponents(3.0f, 8.0f, 2.0f + a, 0.0f, L"scalar +");
      assertComponents(-3.0f, 4.0f, a - b, 0.0f, L"-");
      assertComponents(-1.0f, 4.0f, a - 2.0f, 0.0f, L"- scalar");
      assertComponents(1.0f, -4.0f, 2.0f - a, 0.0f, L"scalar -");
      assertComponents(4.0f, 12.0f, a * b, 0.0f, L"*");
      assertComponents(2.0f, 12.0f, a * 2.0f, 0.0f, L"* scalar");
      assertComponents(2.0f, 12.0f, 2.0f * a, 0.0f, L"scalar *");
      assertComponents(0.25f, 3.0f, a / b, 0.0f, L"/");
      assertComponents(0.5f, 3.0f, a / 2.0f, 0.0f, L"/ scalar");
      assertComponents(2.0f, 1.0f / 3.0f, 2.0f / a, Tolerance, L"scalar /");
      assertComponents(1.0f, 0.0f, a % b, 0.0f, L"%");
    }

    TEST_METHOD(computesTheBitwiseOperatorsAndShifts) {
      const v_f32_2 a{1.0f, -2.0f};
      Assert::AreEqual(~bits(1.0f), bits(x(~a)), L"~", LINE_INFO());
      Assert::AreEqual(bits(-2.0f) & bits(1.0f), bits(y(a & v_f32_2(1.0f))), L"&", LINE_INFO());
      Assert::AreEqual(bits(1.0f) | bits(-2.0f), bits(x(a | v_f32_2(-2.0f))), L"|", LINE_INFO());
      Assert::AreEqual(bits(-2.0f) ^ bits(3.0f), bits(y(a ^ v_f32_2(3.0f))), L"^", LINE_INFO());
      Assert::AreEqual(bits(1.0f) << 1, bits(x(a << Int_32{1})), L"<< Int_32", LINE_INFO());
      Assert::AreEqual(bits(-2.0f) >> 4, bits(y(a >> UInt_32{4})), L">> UInt_32", LINE_INFO());
      const auto shifted = a << v_i32_2(0, 1);
      Assert::AreEqual(bits(1.0f), bits(x(shifted)), L"<< v_i32_2 x", LINE_INFO());
      Assert::AreEqual(bits(-2.0f) << 1, bits(y(shifted)), L"<< v_i32_2 y", LINE_INFO());
      const auto shiftedRight = a >> v_ui32_2(4u, 0u);
      Assert::AreEqual(bits(1.0f) >> 4, bits(x(shiftedRight)), L">> v_ui32_2 x", LINE_INFO());
      Assert::AreEqual(bits(-2.0f), bits(y(shiftedRight)), L">> v_ui32_2 y", LINE_INFO());
      const auto zeros = !v_f32_2(0.0f, 2.0f);
      Assert::AreEqual(-1, x(zeros), L"! x", LINE_INFO());
      Assert::AreEqual(0, y(zeros), L"! y", LINE_INFO());
    }

    TEST_METHOD(compoundAssignmentsMatchTheBinaryOperators) {
      const v_f32_2 a{6.0f, 7.0f};
      const v_f32_2 b{4.0f, 2.0f};
      auto actual = a;
      Assert::IsTrue(allTrue((a + b) == (actual += b)), L"+=", LINE_INFO());
      actual = a;
      Assert::IsTrue(allTrue((a - b) == (actual -= b)), L"-=", LINE_INFO());
      actual = a;
      Assert::IsTrue(allTrue((a * b) == (actual *= b)), L"*=", LINE_INFO());
      actual = a;
      Assert::IsTrue(allTrue((a / b) == (actual /= b)), L"/=", LINE_INFO());
      actual = a;
      Assert::IsTrue(allTrue((a % b) == (actual %= b)), L"%=", LINE_INFO());
      actual = a;
      Assert::IsTrue(allTrue((a & b) == (actual &= b)), L"&=", LINE_INFO());
      actual = a;
      Assert::IsTrue(allTrue((a | b) == (actual |= b)), L"|=", LINE_INFO());
      actual = a;
      Assert::IsTrue(allTrue((a ^ b) == (actual ^= b)), L"^=", LINE_INFO());
      actual = a;
      Assert::IsTrue(allTrue((a << Int_32{2}) == (actual <<= Int_32{2})), L"<<= Int_32", LINE_INFO());
      actual = a;
      Assert::IsTrue(allTrue((a << UInt_32{2}) == (actual <<= UInt_32{2})), L"<<= UInt_32", LINE_INFO());
      actual = a;
      Assert::IsTrue(allTrue((a >> Int_32{2}) == (actual >>= Int_32{2})), L">>= Int_32", LINE_INFO());
      actual = a;
      Assert::IsTrue(allTrue((a >> UInt_32{2}) == (actual >>= UInt_32{2})), L">>= UInt_32", LINE_INFO());
      actual = a;
      Assert::IsTrue(allTrue((a << v_i32_2(1, 2)) == (actual <<= v_i32_2(1, 2))), L"<<= v_i32_2", LINE_INFO());
      actual = a;
      Assert::IsTrue(allTrue((a >> v_ui32_2(1u, 2u)) == (actual >>= v_ui32_2(1u, 2u))), L">>= v_ui32_2", LINE_INFO());
    }

    TEST_METHOD(comparesTwoLanes) {
      const auto a = withUpper(1.0f, 2.0f, 9.0f, -9.0f);
      const auto b = withUpper(2.0f, 2.0f, -9.0f, 9.0f);
      Assert::IsTrue(allTrue((a < b) == v_i32_2(-1, 0)), L"<", LINE_INFO());
      Assert::IsTrue(allTrue((a > b) == v_i32_2(0, 0)), L">", LINE_INFO());
      Assert::IsTrue(allTrue((a <= b) == v_i32_2(-1, -1)), L"<=", LINE_INFO());
      Assert::IsTrue(allTrue((a >= b) == v_i32_2(0, -1)), L">=", LINE_INFO());
      Assert::IsTrue(allTrue((a == b) == v_i32_2(0, -1)), L"==", LINE_INFO());
      Assert::IsTrue(allTrue((a != b) == v_i32_2(-1, 0)), L"!=", LINE_INFO());
      Assert::IsTrue(
          allTrue(withUpper(1.0f, 2.0f, 3.0f, 4.0f) == withUpper(1.0f, 2.0f, 5.0f, 6.0f)), L"upper lanes differ",
          LINE_INFO()
      );
    }

    TEST_METHOD(streamsTwoComponents) {
      std::stringstream stream;
      stream << withNaNAbove(1.0f, 2.5f);
      Assert::AreEqual(std::string("{1, 2.5}"), stream.str(), L"text", LINE_INFO());
    }
  };
}
