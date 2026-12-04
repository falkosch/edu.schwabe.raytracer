#include "vectorization_tests.h"

#include <sstream>

namespace vectorization::test {
  TEST_CLASS(v_f64_8_OperatorsTest) {
  public:
    static v_f64_8 givenA() {
      return v_f64_8(1.5, -2.25, 3.0, -4.75, 5.5, -6.125, 0.5, 8.0);
    }

    static v_f64_8 givenB() {
      return v_f64_8(-0.5, 4.0, 2.5, -1.25, 3.0, 7.0, -8.5, 0.75);
    }

    static v_f64_8 givenC() {
      return v_f64_8(10.0, -20.0, 30.0, 0.25, -50.0, 60.5, 70.0, -80.0);
    }

    TEST_METHOD(computesLaneByLane) {
      const auto a = givenA();
      const auto b = givenB();
      assertLanes(
          [&](const ASizeT i) {
            return a[i] + b[i];
          },
          a + b, L"+", LINE_INFO()
      );
      assertLanes(
          [&](const ASizeT i) {
            return a[i] + 2.5;
          },
          a + 2.5, L"+ scalar", LINE_INFO()
      );
      assertLanes(
          [&](const ASizeT i) {
            return 2.5 + b[i];
          },
          2.5 + b, L"scalar +", LINE_INFO()
      );
      assertLanes(
          [&](const ASizeT i) {
            return a[i] - b[i];
          },
          a - b, L"-", LINE_INFO()
      );
      assertLanes(
          [&](const ASizeT i) {
            return a[i] - 2.5;
          },
          a - 2.5, L"- scalar", LINE_INFO()
      );
      assertLanes(
          [&](const ASizeT i) {
            return 2.5 - b[i];
          },
          2.5 - b, L"scalar -", LINE_INFO()
      );
      assertLanes(
          [&](const ASizeT i) {
            return a[i] * b[i];
          },
          a * b, L"*", LINE_INFO()
      );
      assertLanes(
          [&](const ASizeT i) {
            return a[i] * 2.5;
          },
          a * 2.5, L"* scalar", LINE_INFO()
      );
      assertLanes(
          [&](const ASizeT i) {
            return 2.5 * b[i];
          },
          2.5 * b, L"scalar *", LINE_INFO()
      );
      assertLanes(
          [&](const ASizeT i) {
            return a[i] / b[i];
          },
          a / b, L"/", LINE_INFO()
      );
      assertLanes(
          [&](const ASizeT i) {
            return a[i] / 2.5;
          },
          a / 2.5, L"/ scalar", LINE_INFO()
      );
      assertLanes(
          [&](const ASizeT i) {
            return 2.5 / b[i];
          },
          2.5 / b, L"scalar /", LINE_INFO()
      );
      assertLanes(
          [&](const ASizeT i) {
            return a[i] - std::floor(a[i] / b[i]) * b[i];
          },
          a % b, L"%", LINE_INFO()
      );
      assertLanes(
          [&](const ASizeT i) {
            return -a[i];
          },
          -a, L"negation", LINE_INFO()
      );
    }

    TEST_METHOD(comparesLaneByLane) {
      const v_f64_8 a(1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0, 8.0);
      const v_f64_8 b(1.0, 3.0, 2.0, 4.0, 6.0, 5.0, 7.0, -8.0);
      assertLanes(
          [&](const ASizeT i) {
            return laneMask(a[i] < b[i]);
          },
          a < b, L"<", LINE_INFO()
      );
      assertLanes(
          [&](const ASizeT i) {
            return laneMask(a[i] > b[i]);
          },
          a > b, L">", LINE_INFO()
      );
      assertLanes(
          [&](const ASizeT i) {
            return laneMask(a[i] <= b[i]);
          },
          a <= b, L"<=", LINE_INFO()
      );
      assertLanes(
          [&](const ASizeT i) {
            return laneMask(a[i] >= b[i]);
          },
          a >= b, L">=", LINE_INFO()
      );
      assertLanes(
          [&](const ASizeT i) {
            return laneMask(a[i] == b[i]);
          },
          a == b, L"==", LINE_INFO()
      );
      assertLanes(
          [&](const ASizeT i) {
            return laneMask(a[i] != b[i]);
          },
          a != b, L"!=", LINE_INFO()
      );
      assertLanes(
          [&](const ASizeT i) {
            return laneMask(a[i] == 5.0);
          },
          !(a - v_f64_8(5.0)), L"!", LINE_INFO()
      );
    }

    TEST_METHOD(combinesBits) {
      const auto a = givenA();
      const auto b = givenB();
      assertLanes(
          [&](const ASizeT i) {
            return std::bit_cast<Int_64>(a[i]) & std::bit_cast<Int_64>(b[i]);
          },
          std::bit_cast<v_i64_8>(a & b), L"&", LINE_INFO()
      );
      assertLanes(
          [&](const ASizeT i) {
            return std::bit_cast<Int_64>(a[i]) | std::bit_cast<Int_64>(b[i]);
          },
          std::bit_cast<v_i64_8>(a | b), L"|", LINE_INFO()
      );
      assertLanes(
          [&](const ASizeT i) {
            return std::bit_cast<Int_64>(a[i]) ^ std::bit_cast<Int_64>(b[i]);
          },
          std::bit_cast<v_i64_8>(a ^ b), L"^", LINE_INFO()
      );
      assertLanes(
          [&](const ASizeT i) {
            return ~std::bit_cast<Int_64>(a[i]);
          },
          std::bit_cast<v_i64_8>(~a), L"~", LINE_INFO()
      );
    }

    TEST_METHOD(shiftsBits) {
      const auto a = givenA();
      const v_i64_8 counts(Int_64{0}, Int_64{1}, Int_64{5}, Int_64{31}, Int_64{32}, Int_64{33}, Int_64{62}, Int_64{63});
      const auto bits = [&](const ASizeT i) {
        return std::bit_cast<UInt_64>(a[i]);
      };
      assertLanes(
          [&](const ASizeT i) {
            return bits(i) << counts[i];
          },
          std::bit_cast<v_i64_8>(a << counts), L"<<", LINE_INFO()
      );
      assertLanes(
          [&](const ASizeT i) {
            return bits(i) << 12;
          },
          std::bit_cast<v_i64_8>(a << Int_64{12}), L"<< Int_64", LINE_INFO()
      );
      assertLanes(
          [&](const ASizeT i) {
            return bits(i) << 12;
          },
          std::bit_cast<v_i64_8>(a << UInt_64{12}), L"<< UInt_64", LINE_INFO()
      );
      assertLanes(
          [&](const ASizeT i) {
            return bits(i) >> counts[i];
          },
          std::bit_cast<v_i64_8>(a >> counts), L">>", LINE_INFO()
      );
      assertLanes(
          [&](const ASizeT i) {
            return bits(i) >> 12;
          },
          std::bit_cast<v_i64_8>(a >> Int_64{12}), L">> Int_64", LINE_INFO()
      );
      assertLanes(
          [&](const ASizeT i) {
            return bits(i) >> 12;
          },
          std::bit_cast<v_i64_8>(a >> UInt_64{12}), L">> UInt_64", LINE_INFO()
      );
    }

    TEST_METHOD(assigns) {
      const auto given = givenA();
      const auto other = givenB();
      const auto same = [](const v_f64_8 &x, const v_f64_8 &y) {
        return allTrue(std::bit_cast<v_i64_8>(x) == std::bit_cast<v_i64_8>(y));
      };
      auto v = given;
      v = given;
      Assert::IsTrue(&v == &(v += other), L"+= returns its operand", LINE_INFO());
      Assert::IsTrue(same(given + other, v), L"+=", LINE_INFO());
      v = given;
      Assert::IsTrue(&v == &(v -= other), L"-= returns its operand", LINE_INFO());
      Assert::IsTrue(same(given - other, v), L"-=", LINE_INFO());
      v = given;
      Assert::IsTrue(&v == &(v *= other), L"*= returns its operand", LINE_INFO());
      Assert::IsTrue(same(given * other, v), L"*=", LINE_INFO());
      v = given;
      Assert::IsTrue(&v == &(v /= other), L"/= returns its operand", LINE_INFO());
      Assert::IsTrue(same(given / other, v), L"/=", LINE_INFO());
      v = given;
      Assert::IsTrue(&v == &(v %= other), L"%= returns its operand", LINE_INFO());
      Assert::IsTrue(same(given % other, v), L"%=", LINE_INFO());
      v = given;
      Assert::IsTrue(&v == &(v &= other), L"&= returns its operand", LINE_INFO());
      Assert::IsTrue(same(given & other, v), L"&=", LINE_INFO());
      v = given;
      Assert::IsTrue(&v == &(v |= other), L"|= returns its operand", LINE_INFO());
      Assert::IsTrue(same(given | other, v), L"|=", LINE_INFO());
      v = given;
      Assert::IsTrue(&v == &(v ^= other), L"^= returns its operand", LINE_INFO());
      Assert::IsTrue(same(given ^ other, v), L"^=", LINE_INFO());
      v = given;
      v <<= Int_64{3};
      Assert::IsTrue(same(given << Int_64{3}, v), L"<<= Int_64{3}", LINE_INFO());
      v = given;
      v <<= UInt_64{3};
      Assert::IsTrue(same(given << UInt_64{3}, v), L"<<= UInt_64{3}", LINE_INFO());
      v = given;
      v <<= v_i64_8(Int_64{3});
      Assert::IsTrue(same(given << v_i64_8(Int_64{3}), v), L"<<= v_i64_8(Int_64{3})", LINE_INFO());
      v = given;
      v >>= Int_64{3};
      Assert::IsTrue(same(given >> Int_64{3}, v), L">>= Int_64{3}", LINE_INFO());
      v = given;
      v >>= UInt_64{3};
      Assert::IsTrue(same(given >> UInt_64{3}, v), L">>= UInt_64{3}", LINE_INFO());
      v = given;
      v >>= v_i64_8(Int_64{3});
      Assert::IsTrue(same(given >> v_i64_8(Int_64{3}), v), L">>= v_i64_8(Int_64{3})", LINE_INFO());
    }

    TEST_METHOD(writesToAStream) {
      std::ostringstream stream;
      stream << v_f64_8(1.0, -2.5, 3.0, 4.0, 5.0, 6.0, 7.0, 8.0);
      Assert::AreEqual(std::string("{1, -2.5, 3, 4, 5, 6, 7, 8}"), stream.str(), L"stream", LINE_INFO());
    }
  };
}
