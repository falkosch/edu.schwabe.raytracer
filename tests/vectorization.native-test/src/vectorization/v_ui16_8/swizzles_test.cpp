#include "vectorization_tests.h"

namespace vectorization::test {
  TEST_CLASS(v_ui16_8_SwizzlesTest) {
  public:
    // distinct values, large in the odd lanes
    static v_ui16_8 givenLanes() {
      return lanesOf<v_ui16_8>([](const ASizeT i) {
        return givenLane(i);
      });
    }

    static Int_64 givenLane(const ASizeT i) {
      const auto value = static_cast<Int_64>(i) + 1;
      return static_cast<UInt_16>(i % 2 == 0 ? value : -value);
    }

    TEST_METHOD(swizzlesLanes) {
      const auto given = givenLanes();
      assertLanes(
          [](const ASizeT i) {
            return givenLane(i);
          },
          swizzle<0, 1, 2, 3, 4, 5, 6, 7>(given), L"identity", LINE_INFO()
      );
      assertLanes(
          [](const ASizeT i) {
            return givenLane((7 - i));
          },
          swizzle<7, 6, 5, 4, 3, 2, 1, 0>(given), L"reversed", LINE_INFO()
      );
      assertLanes(
          [](const ASizeT i) {
            return givenLane((i + 3) % 8);
          },
          swizzle<3, 4, 5, 6, 7, 0, 1, 2>(given), L"rotated", LINE_INFO()
      );
      assertLanes(
          [](const ASizeT i) {
            return givenLane(i / 2);
          },
          swizzle<0, 0, 1, 1, 2, 2, 3, 3>(given), L"lower lanes twice", LINE_INFO()
      );
      assertLanes(
          [](const ASizeT i) {
            return givenLane(((i) ^ 1));
          },
          swizzle<1, 0, 3, 2, 5, 4, 7, 6>(given), L"pairs swapped", LINE_INFO()
      );
    }

    TEST_METHOD(broadcastsEachComponent) {
      const auto given = givenLanes();
      forEachIndex<v_ui16_8::SIZE>([&]<ASizeT Index>() {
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
