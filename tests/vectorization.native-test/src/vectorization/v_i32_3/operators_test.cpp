#include "vectorization_tests.h"

#include <sstream>
#include <string>

namespace vectorization::test {
  TEST_CLASS(v_i32_3_OperatorsTest) {
  public:
    // the value as an unsigned 64-bit integer, whose arithmetic wraps around like the lanes'
    static UInt_64 wrapped(const Int_32 value) {
      return static_cast<UInt_64>(value);
    }

    // x, y and z with the given fourth lane
    static v_i32_3 withW(const Int_32 x, const Int_32 y, const Int_32 z, const Int_32 w) {
      return v_i32_3(v_i32_4(x, y, z, w).components);
    }

    TEST_METHOD(computesLaneWiseOperatorsAsTheFourLaneType) {
      forEachSamplePair<v_i32_3>([](const v_i32_3 &a, const v_i32_3 &b) {
        assertLanes(
            [&](const ASizeT i) {
              return wrapped(a[i]) + wrapped(b[i]);
            },
            a + b, L"+", LINE_INFO()
        );
        assertLanes(
            [&](const ASizeT i) {
              return wrapped(a[i]) - wrapped(b[i]);
            },
            a - b, L"-", LINE_INFO()
        );
        assertLanes(
            [&](const ASizeT i) {
              return wrapped(a[i]) * wrapped(b[i]);
            },
            a * b, L"*", LINE_INFO()
        );
        assertLanes(
            [&](const ASizeT i) {
              return a[i] & b[i];
            },
            a & b, L"&", LINE_INFO()
        );
        assertLanes(
            [&](const ASizeT i) {
              return a[i] | b[i];
            },
            a | b, L"|", LINE_INFO()
        );
        assertLanes(
            [&](const ASizeT i) {
              return a[i] ^ b[i];
            },
            a ^ b, L"^", LINE_INFO()
        );
        assertLanes(
            [&](const ASizeT i) {
              return ~a[i];
            },
            ~a, L"~", LINE_INFO()
        );
        assertLanes(
            [&](const ASizeT i) {
              return laneMask(a[i] == 0);
            },
            !a, L"!", LINE_INFO()
        );
        assertLanes(
            [&](const ASizeT i) {
              return Zero<UInt_64>() - wrapped(a[i]);
            },
            -a, L"negate", LINE_INFO()
        );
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
      });
    }

    TEST_METHOD(dividesThreeLanes) {
      // the divisors' fourth lane is 0: it isn't divided
      const auto a = withW(10, 21, 100, 7);
      const auto b = withW(3, 7, 9, 0);
      Assert::IsTrue(allTrue(v_i32_3(Int_32{3}, Int_32{3}, Int_32{11}) == a / b), L"/", LINE_INFO());
      Assert::IsTrue(allTrue(v_i32_3(Int_32{1}, Int_32{0}, Int_32{1}) == a % b), L"%", LINE_INFO());
      Assert::IsTrue(
          allTrue(
              v_i32_3(Int_32{-3}, Int_32{3}, Int_32{-11})
              == v_i32_3(Int_32{-10}, Int_32{21}, Int_32{-100}) / v_i32_3(Int_32{3}, Int_32{7}, Int_32{9})
          ),
          L"signed /", LINE_INFO()
      );
      Assert::IsTrue(
          allTrue(
              v_i32_3(Int_32{-1}, Int_32{0}, Int_32{-1})
              == v_i32_3(Int_32{-10}, Int_32{21}, Int_32{-100}) % v_i32_3(Int_32{3}, Int_32{7}, Int_32{9})
          ),
          L"signed %", LINE_INFO()
      );
    }

    TEST_METHOD(shiftsThreeLanes) {
      forEachSample<v_i32_3>([](const v_i32_3 &a) {
        assertLanes(
            [&](const ASizeT i) {
              return shiftedLeft(a[i], 5, 32);
            },
            a << Int_32{5}, L"<< Int_32", LINE_INFO()
        );
        assertLanes(
            [&](const ASizeT i) {
              return shiftedRight(a[i], 5, 32);
            },
            a >> Int_32{5}, L">> Int_32", LINE_INFO()
        );
        assertLanes(
            [&](const ASizeT i) {
              return shiftedLeft(a[i], 5, 32);
            },
            a << UInt_32{5}, L"<< UInt_32", LINE_INFO()
        );
        assertLanes(
            [&](const ASizeT i) {
              return shiftedRight(a[i], 5, 32);
            },
            a >> UInt_32{5}, L">> UInt_32", LINE_INFO()
        );
        const auto counts = v_i32_3(Int_32{0}, Int_32{1}, Int_32{31});
        assertLanes(
            [&](const ASizeT i) {
              return shiftedLeft(a[i], counts[i], 32);
            },
            a << counts, L"<< vector", LINE_INFO()
        );
        assertLanes(
            [&](const ASizeT i) {
              return shiftedRight(a[i], counts[i], 32);
            },
            a >> counts, L">> vector", LINE_INFO()
        );
        const auto otherCounts = convert<v_ui32_3>(counts);
        assertLanes(
            [&](const ASizeT i) {
              return shiftedLeft(a[i], counts[i], 32);
            },
            a << otherCounts, L"<< other vector", LINE_INFO()
        );
        assertLanes(
            [&](const ASizeT i) {
              return shiftedRight(a[i], counts[i], 32);
            },
            a >> otherCounts, L">> other vector", LINE_INFO()
        );
      });
    }

    TEST_METHOD(compoundAssignmentsMatchTheBinaryOperators) {
      const auto a = v_i32_3(Int_32{100}, Int_32{21}, Int_32{12});
      const auto b = v_i32_3(Int_32{3}, Int_32{7}, Int_32{5});
      const auto counts = v_i32_3(Int_32{1}, Int_32{2}, Int_32{3});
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
      Assert::IsTrue(allTrue((a << counts) == (actual <<= counts)), L"<<= vector", LINE_INFO());
      actual = a;
      Assert::IsTrue(allTrue((a >> counts) == (actual >>= counts)), L">>= vector", LINE_INFO());
      actual = a;
      Assert::IsTrue(
          allTrue((a << convert<v_ui32_3>(counts)) == (actual <<= convert<v_ui32_3>(counts))), L"<<= other", LINE_INFO()
      );
      actual = a;
      Assert::IsTrue(
          allTrue((a >> convert<v_ui32_3>(counts)) == (actual >>= convert<v_ui32_3>(counts))), L">>= other", LINE_INFO()
      );
    }

    TEST_METHOD(equalityOfVectorsEvaluatesOverThreeLanes) {
      const auto left = withW(1, 2, 3, 4);
      const auto right = withW(1, 2, 3, 5);
      Assert::IsTrue(allTrue(left == right), L"the fourth lanes differ, the vectors do not", LINE_INFO());
      Assert::IsFalse(anyTrue(left != right), L"the fourth lanes differ, the vectors do not", LINE_INFO());
      Assert::IsFalse(allTrue(left == v_i32_3(Int_32{1}, Int_32{2}, Int_32{4})), L"z differs", LINE_INFO());
    }

    TEST_METHOD(streamsThreeComponents) {
      std::stringstream stream;
      stream << withW(1, 2, 3, 4);
      Assert::AreEqual(std::string("{1, 2, 3}"), stream.str(), L"text", LINE_INFO());
    }
  };
}
