#include "vectorization_tests.h"

#include <limits>
namespace vectorization::test {
  TEST_CLASS(v_i64_4_OperatorsTest) {
  public:
    TEST_METHOD(testNegationOperator) {
      const v_i64_4 given{10LL, -20LL, 30LL, -40LL};
      const v_i64_4 expected{-10LL, 20LL, -30LL, 40LL};
      const auto actual = -given;
      Assert::IsTrue(allTrue(expected == actual), L"'-' op value mismatch", LINE_INFO());
    }

    TEST_METHOD(testOnesComplementOperator) {
      const auto actual = ~NegativeOne<v_i64_4>();
      Assert::IsTrue(allTrue(Zero<v_i64_4>() == actual), L"'~' op value mismatch", LINE_INFO());
    }

    TEST_METHOD(testLogicalNegationOperator) {
      const v_i64_4 given{0LL, 10LL, 0LL, -1LL};
      const auto actual = !given;
      Assert::AreEqual(MaskAll<v_i64_4::BoolType>(), x(actual), L"'!' op X mismatch", LINE_INFO());
      Assert::AreEqual(Int_64{0}, y(actual), L"'!' op Y mismatch", LINE_INFO());
      Assert::AreEqual(MaskAll<v_i64_4::BoolType>(), z(actual), L"'!' op Z mismatch", LINE_INFO());
      Assert::AreEqual(Int_64{0}, w(actual), L"'!' op W mismatch", LINE_INFO());
    }

    TEST_METHOD(testAddVectorOperator) {
      const v_i64_4 a{10LL, 20LL, 30LL, 40LL};
      const v_i64_4 b{1LL, 2LL, 3LL, 4LL};
      const v_i64_4 expected{11LL, 22LL, 33LL, 44LL};
      Assert::IsTrue(allTrue(expected == (a + b)), L"'+' op value mismatch", LINE_INFO());
    }

    TEST_METHOD(testSubtractVectorOperator) {
      const v_i64_4 a{10LL, 20LL, 30LL, 40LL};
      const v_i64_4 b{1LL, 2LL, 3LL, 4LL};
      const v_i64_4 expected{9LL, 18LL, 27LL, 36LL};
      Assert::IsTrue(allTrue(expected == (a - b)), L"'-' op value mismatch", LINE_INFO());
    }

    TEST_METHOD(testMultiplyVectorOperator) {
      const v_i64_4 a{3LL, -4LL, 3000000000LL, -5LL};
      const v_i64_4 b{5LL, 6LL, 3LL, -7LL};
      const v_i64_4 expected{15LL, -24LL, 9000000000LL, 35LL};
      Assert::IsTrue(allTrue(expected == (a * b)), L"'*' op value mismatch", LINE_INFO());
    }

    TEST_METHOD(testMultiplyVectorOperatorWrapsAround) {
      const v_i64_4 a{std::numeric_limits<Int_64>::max(), std::numeric_limits<Int_64>::min(), 2LL, 1LL};
      const v_i64_4 b{2LL, 2LL, 2LL, 1LL};
      const v_i64_4 expected{-2LL, 0LL, 4LL, 1LL};
      Assert::IsTrue(allTrue(expected == (a * b)), L"'*' op should wrap around", LINE_INFO());
    }

    TEST_METHOD(testBitwiseAndOperator) {
      const v_i64_4 a{Int_64{-1}};
      const v_i64_4 b{10LL, 20LL, 30LL, 40LL};
      const auto actual = a & b;
      Assert::IsTrue(allTrue(b == actual), L"'&' op value mismatch", LINE_INFO());
    }

    TEST_METHOD(testBitwiseOrOperator) {
      const v_i64_4 a{10LL, 0LL, 0LL, 0LL};
      const v_i64_4 b{0LL, 20LL, 0LL, 0LL};
      const v_i64_4 expected{10LL, 20LL, 0LL, 0LL};
      const auto actual = a | b;
      Assert::IsTrue(allTrue(expected == actual), L"'|' op value mismatch", LINE_INFO());
    }

    TEST_METHOD(testBitwiseXorOperator) {
      const v_i64_4 a{10LL, 20LL, 30LL, 40LL};
      const auto actual = a ^ a;
      Assert::IsTrue(allTrue(Zero<v_i64_4>() == actual), L"'^' op value mismatch", LINE_INFO());
    }

    TEST_METHOD(testLeftShiftOperator) {
      const v_i64_4 given{1LL, 2LL, 4LL, 8LL};
      const v_i64_4 shift{0LL, 1LL, 2LL, 3LL};
      const v_i64_4 expected{1LL, 4LL, 16LL, 64LL};
      Assert::IsTrue(allTrue(expected == (given << shift)), L"'<<' op per-lane mismatch", LINE_INFO());
    }

    TEST_METHOD(testLeftShiftScalarOperator) {
      const v_i64_4 given{1LL, 2LL, 4LL, 8LL};
      const v_i64_4 expected{2LL, 4LL, 8LL, 16LL};
      Assert::IsTrue(allTrue(expected == (given << Int_64{1})), L"'<<' scalar mismatch", LINE_INFO());
      Assert::IsTrue(allTrue(expected == (given << UInt_64{1})), L"'<<' unsigned scalar mismatch", LINE_INFO());
    }

    TEST_METHOD(testLeftShiftCrossSignednessOperator) {
      const v_i64_4 given{1LL, 2LL, 4LL, 8LL};
      const v_ui64_4 shift{0ULL, 1ULL, 2ULL, 3ULL};
      const v_i64_4 expected{1LL, 4LL, 16LL, 64LL};
      Assert::IsTrue(allTrue(expected == (given << shift)), L"'<<' cross-sign mismatch", LINE_INFO());
    }

    TEST_METHOD(testRightShiftOperator) {
      const v_i64_4 given{-8LL, -16LL, -32LL, -64LL};
      const v_i64_4 shift{1LL, 2LL, 3LL, 4LL};
      const v_i64_4 expected{-4LL, -4LL, -4LL, -4LL};
      Assert::IsTrue(allTrue(expected == (given >> shift)), L"'>>' op arithmetic shift mismatch", LINE_INFO());
    }

    TEST_METHOD(testRightShiftIsArithmetic) {
      const v_i64_4 given{Int_64{-1}};
      const v_i64_4 shift{1LL, 8LL, 16LL, 32LL};
      const v_i64_4 expected{Int_64{-1}};
      Assert::IsTrue(allTrue(expected == (given >> shift)), L"'>>' must sign-extend", LINE_INFO());
    }

    TEST_METHOD(testRightShiftScalarOperator) {
      const v_i64_4 given{-16LL, -32LL, -64LL, -128LL};
      const v_i64_4 expected{-8LL, -16LL, -32LL, -64LL};
      Assert::IsTrue(allTrue(expected == (given >> Int_64{1})), L"'>>' scalar mismatch", LINE_INFO());
      Assert::IsTrue(allTrue(expected == (given >> UInt_64{1})), L"'>>' unsigned scalar mismatch", LINE_INFO());
    }

    TEST_METHOD(testCompoundLeftShiftAssignOperator) {
      v_i64_4 actual{1LL, 2LL, 4LL, 8LL};
      const v_i64_4 shift{0LL, 1LL, 2LL, 3LL};
      const auto expected = actual << shift;
      actual <<= shift;
      Assert::IsTrue(allTrue(expected == actual), L"'<<=' op value mismatch", LINE_INFO());
    }

    TEST_METHOD(testCompoundRightShiftAssignOperator) {
      v_i64_4 actual{-8LL, -16LL, -32LL, -64LL};
      const v_i64_4 shift{1LL, 2LL, 3LL, 4LL};
      const auto expected = actual >> shift;
      actual >>= shift;
      Assert::IsTrue(allTrue(expected == actual), L"'>>=' op value mismatch", LINE_INFO());
    }

    TEST_METHOD(testEqualsOperator) {
      const v_i64_4 a{10LL, 20LL, 30LL, 40LL};
      const v_i64_4 b{10LL, 99LL, 30LL, 99LL};
      const auto actual = a == b;

      Assert::AreEqual(MaskAll<v_i64_4::BoolType>(), x(actual), L"Equals X mismatch", LINE_INFO());
      Assert::AreEqual(Int_64{0}, y(actual), L"Equals Y mismatch", LINE_INFO());
      Assert::AreEqual(MaskAll<v_i64_4::BoolType>(), z(actual), L"Equals Z mismatch", LINE_INFO());
      Assert::AreEqual(Int_64{0}, w(actual), L"Equals W mismatch", LINE_INFO());
    }

    TEST_METHOD(testNotEqualsOperator) {
      const v_i64_4 a{10LL, 20LL, 30LL, 40LL};
      const v_i64_4 b{10LL, 99LL, 30LL, 99LL};
      const auto actual = a != b;

      Assert::AreEqual(Int_64{0}, x(actual), L"NotEquals X mismatch", LINE_INFO());
      Assert::AreEqual(MaskAll<v_i64_4::BoolType>(), y(actual), L"NotEquals Y mismatch", LINE_INFO());
      Assert::AreEqual(Int_64{0}, z(actual), L"NotEquals Z mismatch", LINE_INFO());
      Assert::AreEqual(MaskAll<v_i64_4::BoolType>(), w(actual), L"NotEquals W mismatch", LINE_INFO());
    }

    TEST_METHOD(testLessThanOperator) {
      const v_i64_4 a{10LL, 50LL, 30LL, 40LL};
      const v_i64_4 b{20LL, 50LL, 10LL, 90LL};
      const auto actual = a < b;

      Assert::AreEqual(MaskAll<v_i64_4::BoolType>(), x(actual), L"'<' X mismatch", LINE_INFO());
      Assert::AreEqual(Int_64{0}, y(actual), L"'<' Y mismatch", LINE_INFO());
      Assert::AreEqual(Int_64{0}, z(actual), L"'<' Z mismatch", LINE_INFO());
      Assert::AreEqual(MaskAll<v_i64_4::BoolType>(), w(actual), L"'<' W mismatch", LINE_INFO());
    }

    TEST_METHOD(testGreaterThanOperator) {
      const v_i64_4 a{20LL, 50LL, 10LL, 90LL};
      const v_i64_4 b{10LL, 50LL, 30LL, 40LL};
      const auto actual = a > b;

      Assert::AreEqual(MaskAll<v_i64_4::BoolType>(), x(actual), L"'>' X mismatch", LINE_INFO());
      Assert::AreEqual(Int_64{0}, y(actual), L"'>' Y mismatch", LINE_INFO());
      Assert::AreEqual(Int_64{0}, z(actual), L"'>' Z mismatch", LINE_INFO());
      Assert::AreEqual(MaskAll<v_i64_4::BoolType>(), w(actual), L"'>' W mismatch", LINE_INFO());
    }

    TEST_METHOD(testCompoundAddAssignOperator) {
      v_i64_4 actual{10LL, 20LL, 30LL, 40LL};
      actual += v_i64_4{1LL, 2LL, 3LL, 4LL};
      const v_i64_4 expected{11LL, 22LL, 33LL, 44LL};
      Assert::IsTrue(allTrue(expected == actual), L"'+=' op value mismatch", LINE_INFO());
    }

    TEST_METHOD(testCompoundSubtractAssignOperator) {
      v_i64_4 actual{10LL, 20LL, 30LL, 40LL};
      actual -= v_i64_4{1LL, 2LL, 3LL, 4LL};
      const v_i64_4 expected{9LL, 18LL, 27LL, 36LL};
      Assert::IsTrue(allTrue(expected == actual), L"'-=' op value mismatch", LINE_INFO());
    }

    TEST_METHOD(testCompoundBitwiseAndAssignOperator) {
      v_i64_4 actual{Int_64{-1}};
      const v_i64_4 b{10LL, 20LL, 30LL, 40LL};
      actual &= b;
      Assert::IsTrue(allTrue(b == actual), L"'&=' op value mismatch", LINE_INFO());
    }

    TEST_METHOD(testCompoundBitwiseOrAssignOperator) {
      v_i64_4 actual{10LL, 20LL, 30LL, 40LL};
      const v_i64_4 b{1LL, 2LL, 3LL, 4LL};
      const auto expected = actual | b;
      actual |= b;
      Assert::IsTrue(allTrue(expected == actual), L"'|=' op value mismatch", LINE_INFO());
    }

    TEST_METHOD(testCompoundBitwiseXorAssignOperator) {
      v_i64_4 actual{10LL, 20LL, 30LL, 40LL};
      const v_i64_4 b{1LL, 2LL, 3LL, 4LL};
      const auto expected = actual ^ b;
      actual ^= b;
      Assert::IsTrue(allTrue(expected == actual), L"'^=' op value mismatch", LINE_INFO());
    }

    TEST_METHOD(testOstreamOutput) {
      const v_i64_4 given{10LL, 20LL, 30LL, 40LL};
      std::ostringstream stream;
      stream << given;
      const auto result = stream.str();
      Assert::IsFalse(result.empty(), L"ostream output should not be empty", LINE_INFO());
    }

    TEST_METHOD(testDivideVectorOperator) {
      const v_i64_4 a{10, 20, 30, 40};
      const v_i64_4 b{2, 5, 10, 8};
      const v_i64_4 expected{5, 4, 3, 5};
      Assert::IsTrue(allTrue(expected == (a / b)), L"'/' op value mismatch", LINE_INFO());
    }


    // a lane divided by 0 is 0 and its remainder the dividend, the lowest value divided by -1 is itself: nothing traps
    TEST_METHOD(dividesByZeroWithoutATrap) {
      const auto a = opaque(v_i64_4{7, std::numeric_limits<Int_64>::min(), -9, 12});
      const auto b = opaque(v_i64_4{0, -1, 0, 5});
      Assert::IsTrue(allTrue(v_i64_4{0, std::numeric_limits<Int_64>::min(), 0, 2} == (a / b)), L"quotients", LINE_INFO());
      Assert::IsTrue(allTrue(v_i64_4{7, 0, -9, 2} == (a % b)), L"remainders", LINE_INFO());
    }

    TEST_METHOD(testModuloVectorOperator) {
      const v_i64_4 a{10, 21, 33, 47};
      const v_i64_4 b{3, 5, 10, 8};
      const v_i64_4 expected{1, 1, 3, 7};
      Assert::IsTrue(allTrue(expected == (a % b)), L"'%' op value mismatch", LINE_INFO());
    }

    TEST_METHOD(testLessThanOrEqualOperator) {
      const v_i64_4 a{1, 2, 3, 4};
      const v_i64_4 b{2, 2, 2, 5};
      const auto result = a <= b;
      // X: 1<=2 true, Y: 2<=2 true, Z: 3<=2 false, W: 4<=5 true
      Assert::AreEqual(Int_64{-1}, x(result), L"X mismatch", LINE_INFO());
      Assert::AreEqual(Int_64{-1}, y(result), L"Y mismatch", LINE_INFO());
      Assert::AreEqual(Int_64{0}, z(result), L"Z mismatch", LINE_INFO());
      Assert::AreEqual(Int_64{-1}, w(result), L"W mismatch", LINE_INFO());
    }

    TEST_METHOD(testGreaterThanOrEqualOperator) {
      const v_i64_4 a{1, 2, 3, 4};
      const v_i64_4 b{2, 2, 2, 5};
      const auto result = a >= b;
      // X: 1>=2 false, Y: 2>=2 true, Z: 3>=2 true, W: 4>=5 false
      Assert::AreEqual(Int_64{0}, x(result), L"X mismatch", LINE_INFO());
      Assert::AreEqual(Int_64{-1}, y(result), L"Y mismatch", LINE_INFO());
      Assert::AreEqual(Int_64{-1}, z(result), L"Z mismatch", LINE_INFO());
      Assert::AreEqual(Int_64{0}, w(result), L"W mismatch", LINE_INFO());
    }

    TEST_METHOD(testCompoundMultiplyAssignOperator) {
      v_i64_4 a{10, 20, 30, 40};
      const v_i64_4 b{2, 3, 5, 4};
      const auto expected = a * b;
      a *= b;
      Assert::IsTrue(allTrue(expected == a), L"'*=' op value mismatch", LINE_INFO());
    }

    TEST_METHOD(testCompoundDivideAssignOperator) {
      v_i64_4 a{10, 20, 30, 40};
      const v_i64_4 b{2, 3, 5, 4};
      const auto expected = a / b;
      a /= b;
      Assert::IsTrue(allTrue(expected == a), L"'/=' op value mismatch", LINE_INFO());
    }

    TEST_METHOD(testCompoundModuloAssignOperator) {
      v_i64_4 a{10, 20, 30, 40};
      const v_i64_4 b{2, 3, 5, 4};
      const auto expected = a % b;
      a %= b;
      Assert::IsTrue(allTrue(expected == a), L"'%%=' op value mismatch", LINE_INFO());
    }
  };
}
