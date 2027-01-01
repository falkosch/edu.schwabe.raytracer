#include "vectorization_tests.h"

#include <sstream>
#include <string>

namespace vectorization::test {
  TEST_CLASS(v_ui64_3_OperatorsTest) {
  public:
    // the value as an unsigned 64-bit integer, whose arithmetic wraps around like the lanes'
    static UInt_64 wrapped(const UInt_64 value) {
      return static_cast<UInt_64>(value);
    }

    // x, y and z with the given fourth lane
    static v_ui64_3 withW(const UInt_64 x, const UInt_64 y, const UInt_64 z, const UInt_64 w) {
      return v_ui64_3(v_ui64_4(x, y, z, w).components);
    }

    TEST_METHOD(computesLaneWiseOperatorsAsTheFourLaneType) {
      forEachSamplePair<v_ui64_3>([](const v_ui64_3 &a, const v_ui64_3 &b) {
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


    // a lane divided by 0 is 0 and its remainder the dividend: nothing traps
    TEST_METHOD(dividesByZeroWithoutATrap) {
      const auto a = opaque(v_ui64_3{7ULL, 0ULL, 9ULL});
      const auto b = opaque(v_ui64_3{0ULL, 3ULL, 0ULL});
      Assert::IsTrue(allTrue(v_ui64_3{0ULL, 0ULL, 0ULL} == (a / b)), L"quotients", LINE_INFO());
      Assert::IsTrue(allTrue(v_ui64_3{7ULL, 0ULL, 9ULL} == (a % b)), L"remainders", LINE_INFO());
    }

    TEST_METHOD(dividesThreeLanes) {
      // the divisors' fourth lane is 0: it isn't divided
      const auto a = withW(10, 21, 100, 7);
      const auto b = withW(3, 7, 9, 0);
      Assert::IsTrue(allTrue(v_ui64_3(UInt_64{3}, UInt_64{3}, UInt_64{11}) == a / b), L"/", LINE_INFO());
      Assert::IsTrue(allTrue(v_ui64_3(UInt_64{1}, UInt_64{0}, UInt_64{1}) == a % b), L"%", LINE_INFO());
    }

    TEST_METHOD(shiftsThreeLanes) {
      forEachSample<v_ui64_3>([](const v_ui64_3 &a) {
        assertLanes(
            [&](const ASizeT i) {
              return shiftedLeft(a[i], 5, 64);
            },
            a << Int_32{5}, L"<< Int_32", LINE_INFO()
        );
        assertLanes(
            [&](const ASizeT i) {
              return a[i] >> 5;
            },
            a >> Int_32{5}, L">> Int_32", LINE_INFO()
        );
        assertLanes(
            [&](const ASizeT i) {
              return shiftedLeft(a[i], 5, 64);
            },
            a << UInt_32{5}, L"<< UInt_32", LINE_INFO()
        );
        assertLanes(
            [&](const ASizeT i) {
              return a[i] >> 5;
            },
            a >> UInt_32{5}, L">> UInt_32", LINE_INFO()
        );
        assertLanes(
            [&](const ASizeT i) {
              return shiftedLeft(a[i], 5, 64);
            },
            a << Int_64{5}, L"<< Int_64", LINE_INFO()
        );
        assertLanes(
            [&](const ASizeT i) {
              return a[i] >> 5;
            },
            a >> Int_64{5}, L">> Int_64", LINE_INFO()
        );
        assertLanes(
            [&](const ASizeT i) {
              return shiftedLeft(a[i], 5, 64);
            },
            a << UInt_64{5}, L"<< UInt_64", LINE_INFO()
        );
        assertLanes(
            [&](const ASizeT i) {
              return a[i] >> 5;
            },
            a >> UInt_64{5}, L">> UInt_64", LINE_INFO()
        );
        const auto counts = v_ui64_3(UInt_64{0}, UInt_64{1}, UInt_64{63});
        assertLanes(
            [&](const ASizeT i) {
              return shiftedLeft(a[i], counts[i], 64);
            },
            a << counts, L"<< vector", LINE_INFO()
        );
        assertLanes(
            [&](const ASizeT i) {
              return a[i] >> counts[i];
            },
            a >> counts, L">> vector", LINE_INFO()
        );
        const auto otherCounts = convert<v_i64_3>(counts);
        assertLanes(
            [&](const ASizeT i) {
              return shiftedLeft(a[i], counts[i], 64);
            },
            a << otherCounts, L"<< other vector", LINE_INFO()
        );
        assertLanes(
            [&](const ASizeT i) {
              return a[i] >> counts[i];
            },
            a >> otherCounts, L">> other vector", LINE_INFO()
        );
      });
    }

    TEST_METHOD(compoundAssignmentsMatchTheBinaryOperators) {
      const auto a = v_ui64_3(UInt_64{100}, UInt_64{21}, UInt_64{12});
      const auto b = v_ui64_3(UInt_64{3}, UInt_64{7}, UInt_64{5});
      const auto counts = v_ui64_3(UInt_64{1}, UInt_64{2}, UInt_64{3});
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
      Assert::IsTrue(allTrue((a << Int_64{2}) == (actual <<= Int_64{2})), L"<<= Int_64", LINE_INFO());
      actual = a;
      Assert::IsTrue(allTrue((a << UInt_64{2}) == (actual <<= UInt_64{2})), L"<<= UInt_64", LINE_INFO());
      actual = a;
      Assert::IsTrue(allTrue((a >> Int_32{2}) == (actual >>= Int_32{2})), L">>= Int_32", LINE_INFO());
      actual = a;
      Assert::IsTrue(allTrue((a >> UInt_32{2}) == (actual >>= UInt_32{2})), L">>= UInt_32", LINE_INFO());
      actual = a;
      Assert::IsTrue(allTrue((a >> Int_64{2}) == (actual >>= Int_64{2})), L">>= Int_64", LINE_INFO());
      actual = a;
      Assert::IsTrue(allTrue((a >> UInt_64{2}) == (actual >>= UInt_64{2})), L">>= UInt_64", LINE_INFO());
      actual = a;
      Assert::IsTrue(allTrue((a << counts) == (actual <<= counts)), L"<<= vector", LINE_INFO());
      actual = a;
      Assert::IsTrue(allTrue((a >> counts) == (actual >>= counts)), L">>= vector", LINE_INFO());
      actual = a;
      Assert::IsTrue(
          allTrue((a << convert<v_i64_3>(counts)) == (actual <<= convert<v_i64_3>(counts))), L"<<= other", LINE_INFO()
      );
      actual = a;
      Assert::IsTrue(
          allTrue((a >> convert<v_i64_3>(counts)) == (actual >>= convert<v_i64_3>(counts))), L">>= other", LINE_INFO()
      );
    }

    TEST_METHOD(equalityOfVectorsEvaluatesOverThreeLanes) {
      const auto left = withW(1, 2, 3, 4);
      const auto right = withW(1, 2, 3, 5);
      Assert::IsTrue(allTrue(left == right), L"the fourth lanes differ, the vectors do not", LINE_INFO());
      Assert::IsFalse(anyTrue(left != right), L"the fourth lanes differ, the vectors do not", LINE_INFO());
      Assert::IsFalse(allTrue(left == v_ui64_3(UInt_64{1}, UInt_64{2}, UInt_64{4})), L"z differs", LINE_INFO());
    }

    TEST_METHOD(streamsThreeComponents) {
      std::stringstream stream;
      stream << withW(1, 2, 3, 4);
      Assert::AreEqual(std::string("{1, 2, 3}"), stream.str(), L"text", LINE_INFO());
    }
  };
}
