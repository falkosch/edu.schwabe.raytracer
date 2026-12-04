#include "vectorization_tests.h"

namespace vectorization::test {
  TEST_CLASS(v_ui8_32_SwizzlesTest) {
  public:
    // distinct values, large in the odd lanes
    static v_ui8_32 givenLanes() {
      return lanesOf<v_ui8_32>([](const ASizeT i) {
        return givenLane(i);
      });
    }

    static Int_64 givenLane(const ASizeT i) {
      const auto value = static_cast<Int_64>(i) + 1;
      return static_cast<UInt_8>(i % 2 == 0 ? value : -value);
    }

    TEST_METHOD(swizzlesLanesWithinTheHalves) {
      const auto given = givenLanes();
      assertLanes(
          [](const ASizeT i) {
            return givenLane(i / 16 * 16 + i % 16);
          },
          swizzle<0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15>(given), L"identity", LINE_INFO()
      );
      assertLanes(
          [](const ASizeT i) {
            return givenLane(i / 16 * 16 + (15 - i % 16));
          },
          swizzle<15, 14, 13, 12, 11, 10, 9, 8, 7, 6, 5, 4, 3, 2, 1, 0>(given), L"reversed", LINE_INFO()
      );
      assertLanes(
          [](const ASizeT i) {
            return givenLane(i / 16 * 16 + (i % 16 + 3) % 16);
          },
          swizzle<3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 0, 1, 2>(given), L"rotated", LINE_INFO()
      );
      assertLanes(
          [](const ASizeT i) {
            return givenLane(i / 16 * 16 + i % 16 / 2);
          },
          swizzle<0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7>(given), L"lower lanes twice", LINE_INFO()
      );
      assertLanes(
          [](const ASizeT i) {
            return givenLane(i / 16 * 16 + ((i % 16) ^ 1));
          },
          swizzle<1, 0, 3, 2, 5, 4, 7, 6, 9, 8, 11, 10, 13, 12, 15, 14>(given), L"pairs swapped", LINE_INFO()
      );
    }

    TEST_METHOD(broadcastsEachComponent) {
      const auto given = givenLanes();
      forEachIndex<v_ui8_32::SIZE>([&]<ASizeT Index>() {
        assertLanes(
            [](ASizeT) {
              return givenLane(Index);
            },
            broadcastComponent<Index>(given), L"broadcast", LINE_INFO()
        );
      });
    }
  };
}
