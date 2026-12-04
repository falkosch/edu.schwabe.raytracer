#include "vectorization_tests.h"

#include <algorithm>
#include <limits>

namespace vectorization::test {
  TEST_CLASS(v_i32_3_FunctionsTest) {
  public:
    // the value as an unsigned 64-bit integer, whose arithmetic wraps around like the lanes'
    static UInt_64 wrapped(const Int_32 value) {
      return static_cast<UInt_64>(value);
    }

    static void assertComponents(
        const v_i32_3::ValueType expectedX, const v_i32_3::ValueType expectedY, const v_i32_3::ValueType expectedZ,
        const v_i32_3 &actual, const wchar_t *message = L"components"
    ) {
      Assert::AreEqual(expectedX, x(actual), message, LINE_INFO());
      Assert::AreEqual(expectedY, y(actual), message, LINE_INFO());
      Assert::AreEqual(expectedZ, z(actual), message, LINE_INFO());
    }

    // x, y and z with the given fourth lane
    static v_i32_3 withW(const Int_32 x, const Int_32 y, const Int_32 z, const Int_32 w) {
      return v_i32_3(v_i32_4(x, y, z, w).components);
    }

    TEST_METHOD(computesLaneWiseFunctionsAsTheFourLaneType) {
      forEachSamplePair<v_i32_3>([](const v_i32_3 &a, const v_i32_3 &b) {
        assertLanes(
            [&](const ASizeT i) {
              return std::min(a[i], b[i]);
            },
            min(a, b), L"min", LINE_INFO()
        );
        assertLanes(
            [&](const ASizeT i) {
              return std::max(a[i], b[i]);
            },
            max(a, b), L"max", LINE_INFO()
        );
        assertLanes(
            [&](const ASizeT i) {
              return wrapped(a[i]) * wrapped(a[i]);
            },
            sqr(a), L"sqr", LINE_INFO()
        );
        assertLanes(
            [&](const ASizeT i) {
              return wrapped(a[i]) * wrapped(b[i]) + wrapped(a[i]);
            },
            multiplyAdd(a, b, a), L"multiplyAdd", LINE_INFO()
        );
        assertLanes(
            [&](const ASizeT i) {
              return wrapped(a[i]) * wrapped(b[i]) - wrapped(b[i]);
            },
            multiplySub(a, b, b), L"multiplySub", LINE_INFO()
        );
        assertLanes(
            [&](const ASizeT i) {
              return wrapped(b[i]) - wrapped(a[i]) * wrapped(b[i]);
            },
            negativeMultiplyAdd(a, b, b), L"negativeMultiplyAdd", LINE_INFO()
        );
        assertLanes(
            [&](const ASizeT i) {
              return Zero<UInt_64>() - wrapped(a[i]) * wrapped(b[i]) - wrapped(a[i]);
            },
            negativeMultiplySub(a, b, a), L"negativeMultiplySub", LINE_INFO()
        );
        assertLanes(
            [&](const ASizeT i) {
              return i == 1 ? wrapped(a[i]) + wrapped(b[i]) : wrapped(a[i]) - wrapped(b[i]);
            },
            addSubtract(a, b), L"addSubtract", LINE_INFO()
        );
        assertLanes(
            [&](const ASizeT i) {
              return wrapped(a[i]) * wrapped(b[i]) + (i == 1 ? wrapped(b[i]) : Zero<UInt_64>() - wrapped(b[i]));
            },
            multiplyAddSub(a, b, b), L"multiplyAddSub", LINE_INFO()
        );
        assertLanes(
            [&](const ASizeT i) {
              return wrapped(a[i]) * wrapped(b[i]) + (i == 1 ? Zero<UInt_64>() - wrapped(b[i]) : wrapped(b[i]));
            },
            multiplySubAdd(a, b, b), L"multiplySubAdd", LINE_INFO()
        );
        assertLanes(
            [&](const ASizeT i) {
              return ~wrapped(a[i]) & wrapped(b[i]);
            },
            andnot(a, b), L"andnot", LINE_INFO()
        );
        assertLanes(
            [&](const ASizeT i) {
              return a[i] < 0 ? Zero<UInt_64>() - wrapped(a[i]) : wrapped(a[i]);
            },
            abs(a), L"abs", LINE_INFO()
        );
      });
    }

    TEST_METHOD(clampsAndComputesTheRemainder) {
      const auto given = v_i32_3(Int_32{10}, Int_32{20}, Int_32{30});
      Assert::IsTrue(
          allTrue(
              v_i32_3(Int_32{12}, Int_32{20}, Int_32{25})
              == clamp(given, v_i32_3(Int_32{12}, Int_32{12}, Int_32{12}), v_i32_3(Int_32{25}, Int_32{25}, Int_32{25}))
          ),
          L"clamp", LINE_INFO()
      );
      Assert::IsTrue(
          allTrue(v_i32_3(Int_32{1}, Int_32{2}, Int_32{0}) == modulo(given, v_i32_3(Int_32{3}, Int_32{6}, Int_32{5}))),
          L"modulo", LINE_INFO()
      );
    }

    TEST_METHOD(computesHorizontalFunctionsOverThreeComponents) {
      // the fourth lane would be the minimum, maximum and most of the sums
      const auto low = withW(3, 1, 4, 0);
      const auto high = withW(3, 1, 4, 100);
      Assert::AreEqual(Int_32{1}, min(high), L"min", LINE_INFO());
      Assert::IsTrue(allTrue(v_i32_3(Int_32{1}) == minv(low)), L"minv", LINE_INFO());
      Assert::AreEqual(Int_32{4}, max(low), L"max", LINE_INFO());
      Assert::IsTrue(allTrue(v_i32_3(Int_32{4}) == maxv(high)), L"maxv", LINE_INFO());
      Assert::AreEqual(Int_32{8}, horizontalSum(high), L"horizontalSum", LINE_INFO());
      Assert::IsTrue(allTrue(v_i32_3(Int_32{8}) == horizontalSumv(high)), L"horizontalSumv", LINE_INFO());
      Assert::AreEqual(Int_32{26}, dot(high, high), L"dot", LINE_INFO());
      Assert::IsTrue(allTrue(v_i32_3(Int_32{26}) == dotv(high, high)), L"dotv", LINE_INFO());
      Assert::AreEqual(Int_32{8}, length(high), L"length", LINE_INFO());
      Assert::IsTrue(allTrue(v_i32_3(Int_32{8}) == lengthv(high)), L"lengthv", LINE_INFO());
      Assert::AreEqual(Int_32{5}, distance(high, withW(1, 2, 6, 0)), L"distance", LINE_INFO());
      Assert::IsTrue(allTrue(v_i32_3(Int_32{5}) == distancev(withW(1, 2, 6, 0), high)), L"distancev", LINE_INFO());
      Assert::AreEqual(VectorIndices::Y, argmin(high), L"argmin", LINE_INFO());
      Assert::AreEqual(VectorIndices::Z, argmax(high), L"argmax", LINE_INFO());
      Assert::AreEqual(VectorIndices::Z, argmin(withW(2, 2, 2, 1)), L"argmin of equal ones", LINE_INFO());
      Assert::AreEqual(VectorIndices::Z, argmax(withW(2, 2, 2, 3)), L"argmax of equal ones", LINE_INFO());
    }

    TEST_METHOD(testsTheBitsOfThreeLanes) {
      const auto all = withW(-1, -1, -1, 0);
      const auto none = withW(0, 0, 0, -1);
      const auto some = withW(0, 1, 0, -1);
      Assert::IsTrue(allTrue(all), L"allTrue", LINE_INFO());
      Assert::IsFalse(anyFalse(all), L"anyFalse", LINE_INFO());
      Assert::IsTrue(allFalse(none), L"allFalse", LINE_INFO());
      Assert::IsFalse(anyTrue(none), L"anyTrue", LINE_INFO());
      Assert::IsTrue(anyTrue(some), L"anyTrue of one bit", LINE_INFO());
      Assert::IsTrue(anyFalse(some), L"anyFalse of some", LINE_INFO());
      Assert::IsFalse(allTrue(withW(-1, 1, -1, -1)), L"allTrue needs all bits", LINE_INFO());
    }

    TEST_METHOD(detectsNegativeComponentsOfThree) {
      Assert::AreEqual(v_i32_3::BoolType{0b101}, isNegative(withW(-1, 0, -3, -4)), L"x and z", LINE_INFO());
      Assert::AreEqual(v_i32_3::BoolType{0}, isNegative(withW(1, 0, 3, -4)), L"the fourth lane", LINE_INFO());
    }
  };
}
