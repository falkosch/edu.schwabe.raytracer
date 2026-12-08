#include "vectorization_tests.h"

namespace vectorization::test {
  TEST_CLASS(v_f64_8_ConversionsTest) {
  public:
    TEST_METHOD(widensFloats) {
      const auto given = lanesOf<v_f32_8>([](const ASizeT i) {
        return (i % 2 == 0 ? 1.1f : -3.7e20f) * static_cast<Float_32>(i + 1);
      });
      assertLanes(
          [&](const ASizeT i) {
            return static_cast<Float_64>(given[i]);
          },
          convert<v_f64_8>(given), L"v_f64_8", LINE_INFO()
      );
    }

    TEST_METHOD(roundsToSinglePrecision) {
      const auto given = lanesOf<v_f64_8>([](const ASizeT i) {
        return (i % 2 == 0 ? 0.1 : -1e30 / 3.0) * static_cast<Float_64>(i + 1);
      });
      assertLanes(
          [&](const ASizeT i) {
            return static_cast<Float_32>(given[i]);
          },
          convert<v_f32_8>(given), L"v_f32_8", LINE_INFO()
      );
    }

    TEST_METHOD(convertsIntegersExactly) {
      forEachSample<v_i32_8>([](const v_i32_8 &v) {
        assertLanes(
            [&](const ASizeT i) {
              return static_cast<Float_64>(v[i]);
            },
            convert<v_f64_8>(v), L"v_i32_8", LINE_INFO()
        );
      });
      forEachSample<v_ui32_8>([](const v_ui32_8 &v) {
        assertLanes(
            [&](const ASizeT i) {
              return static_cast<Float_64>(v[i]);
            },
            convert<v_f64_8>(v), L"v_ui32_8", LINE_INFO()
        );
      });
    }

    TEST_METHOD(roundsDoublesToTheNearestSixtyFourBitInteger) {
      const v_f64_8 given{0.5, 1.5, -2.5, 2.75, 7.0, -7.0, 2251799813685247.0, -1e15 - 0.5};
      const auto actual = convert<v_i64_8>(given);
      const std::array<Int_64, v_i64_8::SIZE> expected{0, 2, -2, 3, 7, -7, 2251799813685247, -1000000000000000};
      for (ASizeT lane = 0; lane < v_i64_8::SIZE; ++lane) {
        Assert::AreEqual(expected[lane], actual[lane], L"lane", LINE_INFO());
      }
    }
  };
}
