#include "vectorization_tests.h"

#include <sstream>
#include <string>

namespace vectorization::test {
  TEST_CLASS(v_ui32_2_OperatorsTest) {
  public:
    // the value as an unsigned 64-bit integer, whose arithmetic wraps around like the lanes'
    static UInt_64 wrapped(const UInt_32 value) {
      return static_cast<UInt_64>(value);
    }

    // x and y with the given upper lanes
    static v_ui32_2 withZW(const UInt_32 x, const UInt_32 y, const UInt_32 z, const UInt_32 w) {
      return v_ui32_2(v_ui32_4(x, y, z, w).components);
    }

    TEST_METHOD(computesLaneWiseOperatorsAsTheFourLaneType) {
      forEachSamplePair<v_ui32_2>([](const v_ui32_2 &a, const v_ui32_2 &b) {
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

    TEST_METHOD(dividesTwoLanes) {
      // the divisors' upper lanes are 0: they aren't divided
      const auto a = withZW(10, 100, 7, 7);
      const auto b = withZW(3, 9, 0, 0);
      Assert::IsTrue(allTrue(v_ui32_2(UInt_32{3}, UInt_32{11}) == a / b), L"/", LINE_INFO());
      Assert::IsTrue(allTrue(v_ui32_2(UInt_32{1}, UInt_32{1}) == a % b), L"%", LINE_INFO());
    }

    TEST_METHOD(shiftsTwoLanes) {
      forEachSample<v_ui32_2>([](const v_ui32_2 &a) {
        assertLanes(
            [&](const ASizeT i) {
              return shiftedLeft(a[i], 5, 32);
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
              return shiftedLeft(a[i], 5, 32);
            },
            a << UInt_32{5}, L"<< UInt_32", LINE_INFO()
        );
        assertLanes(
            [&](const ASizeT i) {
              return a[i] >> 5;
            },
            a >> UInt_32{5}, L">> UInt_32", LINE_INFO()
        );
        const auto counts = v_ui32_2(UInt_32{1}, UInt_32{31});
        assertLanes(
            [&](const ASizeT i) {
              return shiftedLeft(a[i], counts[i], 32);
            },
            a << counts, L"<< vector", LINE_INFO()
        );
        assertLanes(
            [&](const ASizeT i) {
              return a[i] >> counts[i];
            },
            a >> counts, L">> vector", LINE_INFO()
        );
        const auto otherCounts = convert<v_i32_2>(counts);
        assertLanes(
            [&](const ASizeT i) {
              return shiftedLeft(a[i], counts[i], 32);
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
      const auto a = v_ui32_2(UInt_32{100}, UInt_32{21});
      const auto b = v_ui32_2(UInt_32{3}, UInt_32{7});
      const auto counts = v_ui32_2(UInt_32{1}, UInt_32{2});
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
          allTrue((a << convert<v_i32_2>(counts)) == (actual <<= convert<v_i32_2>(counts))), L"<<= other", LINE_INFO()
      );
      actual = a;
      Assert::IsTrue(
          allTrue((a >> convert<v_i32_2>(counts)) == (actual >>= convert<v_i32_2>(counts))), L">>= other", LINE_INFO()
      );
    }

    TEST_METHOD(equalityOfVectorsEvaluatesOverTwoLanes) {
      const auto left = withZW(1, 2, 3, 4);
      const auto right = withZW(1, 2, 5, 6);
      Assert::IsTrue(allTrue(left == right), L"the upper lanes differ, the vectors do not", LINE_INFO());
      Assert::IsFalse(anyTrue(left != right), L"the upper lanes differ, the vectors do not", LINE_INFO());
      Assert::IsFalse(allTrue(left == v_ui32_2(UInt_32{1}, UInt_32{3})), L"y differs", LINE_INFO());
    }

    TEST_METHOD(streamsTwoComponents) {
      std::stringstream stream;
      stream << withZW(1, 2, 3, 4);
      Assert::AreEqual(std::string("{1, 2}"), stream.str(), L"text", LINE_INFO());
    }
  };
}
