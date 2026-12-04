#include "vectorization_tests.h"

namespace vectorization::test {
  TEST_CLASS(v_f64_4_ConversionsTest) {
  public:
    TEST_METHOD(widensFloats) {
      const auto given = lanesOf<v_f32_4>([](const ASizeT i) {
        return (i % 2 == 0 ? 1.1f : -3.7e20f) * static_cast<Float_32>(i + 1);
      });
      assertLanes(
          [&](const ASizeT i) {
            return static_cast<Float_64>(given[i]);
          },
          convert<v_f64_4>(given), L"v_f64_4", LINE_INFO()
      );
    }

    TEST_METHOD(roundsToSinglePrecision) {
      const auto given = lanesOf<v_f64_4>([](const ASizeT i) {
        return (i % 2 == 0 ? 0.1 : -1e30 / 3.0) * static_cast<Float_64>(i + 1);
      });
      assertLanes(
          [&](const ASizeT i) {
            return static_cast<Float_32>(given[i]);
          },
          convert<v_f32_4>(given), L"v_f32_4", LINE_INFO()
      );
    }

    TEST_METHOD(convertsIntegersExactly) {
      forEachSample<v_i32_4>([](const v_i32_4 &v) {
        assertLanes(
            [&](const ASizeT i) {
              return static_cast<Float_64>(v[i]);
            },
            convert<v_f64_4>(v), L"v_i32_4", LINE_INFO()
        );
      });
      forEachSample<v_ui32_4>([](const v_ui32_4 &v) {
        assertLanes(
            [&](const ASizeT i) {
              return static_cast<Float_64>(v[i]);
            },
            convert<v_f64_4>(v), L"v_ui32_4", LINE_INFO()
        );
      });
    }

    // the sample values of 64-bit integers below 2^51 in magnitude, where the conversions are exact
    static std::vector<Int_64> exactIntegers() {
      std::vector<Int_64> values;
      for (const auto value : sampleValues<Int_64>()) {
        if (value > -(Int_64{1} << 51) && value < (Int_64{1} << 51)) {
          values.push_back(value);
        }
      }
      return values;
    }

    TEST_METHOD(convertsSixtyFourBitIntegersExactlyBelowTwoToThe51) {
      const auto values = exactIntegers();
      Assert::IsTrue(values.size() > ASizeT{200}, L"samples", LINE_INFO());
      for (auto first = Zero<ASizeT>(); first < values.size(); ++first) {
        const auto given = lanesOf<v_i64_4>([&](const ASizeT i) {
          return values[(first + i * 37) % values.size()];
        });
        const auto doubles = convert<v_f64_4>(given);
        assertLanes(
            [&](const ASizeT i) {
              return static_cast<Float_64>(given[i]);
            },
            doubles, L"v_f64_4", LINE_INFO()
        );
        assertLanes(
            [&](const ASizeT i) {
              return given[i];
            },
            convert<v_i64_4>(doubles), L"back to v_i64_4", LINE_INFO()
        );
        assertLanes(
            [&](const ASizeT i) {
              return static_cast<Float_64>(given[i]);
            },
            convert<v_f64_2>(given), L"v_f64_2", LINE_INFO()
        );
      }
    }

    TEST_METHOD(roundsDoublesToTheNearestSixtyFourBitInteger) {
      const v_f64_4 given{0.5, 1.5, -2.5, 2.75};
      const auto actual = convert<v_i64_4>(given);
      // halfway cases to the even integer
      Assert::AreEqual(Int_64{0}, x(actual), L"0.5", LINE_INFO());
      Assert::AreEqual(Int_64{2}, y(actual), L"1.5", LINE_INFO());
      Assert::AreEqual(Int_64{-2}, z(actual), L"-2.5", LINE_INFO());
      Assert::AreEqual(Int_64{3}, w(actual), L"2.75", LINE_INFO());
      // the largest magnitudes the conversion is exact for
      const auto large = convert<v_i64_4>(v_f64_4(-2251799813685247.0, 2251799813685247.0, 1e15 + 0.5, -1e15 - 0.5));
      Assert::AreEqual(Int_64{-2251799813685247}, x(large), L"-(2^51 - 1)", LINE_INFO());
      Assert::AreEqual(Int_64{2251799813685247}, y(large), L"2^51 - 1", LINE_INFO());
      Assert::AreEqual(Int_64{1000000000000000}, z(large), L"1e15 + 0.5", LINE_INFO());
      Assert::AreEqual(Int_64{-1000000000000000}, w(large), L"-1e15 - 0.5", LINE_INFO());
    }

    TEST_METHOD(convertsBetweenTwoAndFourDoubles) {
      const auto two = convert<v_f64_2>(v_f64_4(1.0, -2.0, 3.0, 4.0));
      Assert::AreEqual(1.0, x(two), L"x", LINE_INFO());
      Assert::AreEqual(-2.0, y(two), L"y", LINE_INFO());
      const auto four = convert<v_f64_4>(v_f64_2(5.0, -6.0));
      Assert::IsTrue(allTrue(four == v_f64_4(5.0, -6.0, 0.0, 0.0)), L"z and w are 0", LINE_INFO());
    }

    TEST_METHOD(convertsBetweenDoublesAndTwoUnsignedSixtyFourBitIntegers) {
      const auto rounded = convert<v_ui64_2>(v_f64_4(1.4, 2.6, 7.0, 9.0));
      Assert::AreEqual(UInt_64{1}, x(rounded), L"1.4", LINE_INFO());
      Assert::AreEqual(UInt_64{3}, y(rounded), L"2.6", LINE_INFO());
      const v_ui64_2 given{UInt_64{3}, UInt_64{1} << 40};
      Assert::IsTrue(allTrue(convert<v_f64_4>(given) == v_f64_4(3.0, 1099511627776.0, 0.0, 0.0)), L"v_f64_4",
                     LINE_INFO());
      const auto two = convert<v_f64_2>(given);
      Assert::AreEqual(3.0, x(two), L"x", LINE_INFO());
      Assert::AreEqual(1099511627776.0, y(two), L"y", LINE_INFO());
    }
  };
}
