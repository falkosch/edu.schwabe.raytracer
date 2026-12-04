#include "vectorization_tests.h"

namespace vectorization::test {
  TEST_CLASS(v_ui8_32_BlendsTest) {
  public:
    static v_ui8_32 first() {
      return lanesOf<v_ui8_32>([](const ASizeT i) {
        return i + 1;
      });
    }

    static v_ui8_32 second() {
      return lanesOf<v_ui8_32>([](const ASizeT i) {
        return i + 101;
      });
    }

    TEST_METHOD(blendsBySelectors) {
      assertLanes(
          []([[maybe_unused]] const ASizeT i) {
            return false ? i + 101 : i + 1;
          },
          blend<
              false, false, false, false, false, false, false, false, false, false, false, false, false, false, false,
              false, false, false, false, false, false, false, false, false, false, false, false, false, false, false,
              false, false>(first(), second()),
          L"none", LINE_INFO()
      );
      assertLanes(
          []([[maybe_unused]] const ASizeT i) {
            return true ? i + 101 : i + 1;
          },
          blend<
              true, true, true, true, true, true, true, true, true, true, true, true, true, true, true, true, true,
              true, true, true, true, true, true, true, true, true, true, true, true, true, true, true>(
              first(), second()
          ),
          L"all", LINE_INFO()
      );
      assertLanes(
          []([[maybe_unused]] const ASizeT i) {
            return i % 2 == 1 ? i + 101 : i + 1;
          },
          blend<
              false, true, false, true, false, true, false, true, false, true, false, true, false, true, false, true,
              false, true, false, true, false, true, false, true, false, true, false, true, false, true, false, true>(
              first(), second()
          ),
          L"odd lanes", LINE_INFO()
      );
      assertLanes(
          []([[maybe_unused]] const ASizeT i) {
            return i % 4 == 0 ? i + 101 : i + 1;
          },
          blend<
              true, false, false, false, true, false, false, false, true, false, false, false, true, false, false,
              false, true, false, false, false, true, false, false, false, true, false, false, false, true, false,
              false, false>(first(), second()),
          L"every fourth lane", LINE_INFO()
      );
      assertLanes(
          []([[maybe_unused]] const ASizeT i) {
            return i >= 16 ? i + 101 : i + 1;
          },
          blend<
              false, false, false, false, false, false, false, false, false, false, false, false, false, false, false,
              false, true, true, true, true, true, true, true, true, true, true, true, true, true, true, true, true>(
              first(), second()
          ),
          L"upper half", LINE_INFO()
      );
      assertLanes(
          []([[maybe_unused]] const ASizeT i) {
            return (i < 3 || i == 30) ? i + 101 : i + 1;
          },
          blend<
              true, true, true, false, false, false, false, false, false, false, false, false, false, false, false,
              false, false, false, false, false, false, false, false, false, false, false, false, false, false, false,
              true, false>(first(), second()),
          L"differing halves", LINE_INFO()
      );
    }

    TEST_METHOD(blendsSingleLanes) {
      forEachIndex<v_ui8_32::SIZE>([]<ASizeT Lane>() {
        const auto actual = []<ASizeT... Indices>(std::integer_sequence<ASizeT, Indices...>) {
          return blend<(Indices == Lane)...>(first(), second());
        }(std::make_integer_sequence<ASizeT, v_ui8_32::SIZE>{});
        assertLanes(
            [](const ASizeT i) {
              return i == Lane ? i + 101 : i + 1;
            },
            actual, L"single lane", LINE_INFO()
        );
      });
    }

    TEST_METHOD(blendsByMask) {
      for (auto lane = Zero<ASizeT>(); lane < v_ui8_32::SIZE; ++lane) {
        const auto mask = lanesOf<v_ui8_32>([&](const ASizeT i) {
          return laneMask(i == lane);
        });
        assertLanes(
            [&](const ASizeT i) {
              return i == lane ? i + 101 : i + 1;
            },
            blendMasked(first(), second(), mask), L"mask of a single lane", LINE_INFO()
        );
        assertLanes(
            [&](const ASizeT i) {
              return i == lane ? i + 1 : i + 101;
            },
            blendMasked(first(), second(), ~mask), L"mask of all other lanes", LINE_INFO()
        );
      }
    }
  };
}
