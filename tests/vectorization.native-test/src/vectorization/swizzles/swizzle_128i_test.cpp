#include "vectorization_tests.h"

namespace vectorization::test {
  TEST_CLASS(Swizzle128iTest) {
  public:
    TEST_METHOD(swizzles16BitLanes) {
      const auto given = lanesOf<v_i16_8>([](const ASizeT i) {
        return i + 1;
      });
      assertLanes(
          [](const ASizeT i) {
            return (7 - i) + 1;
          },
          v_i16_8(swizzle16<7, 6, 5, 4, 3, 2, 1, 0>(given.components)), L"reversed", LINE_INFO()
      );
      assertLanes(
          [](const ASizeT i) {
            return (i + 3) % 8 + 1;
          },
          v_i16_8(swizzle16<3, 4, 5, 6, 7, 0, 1, 2>(given.components)), L"rotated", LINE_INFO()
      );
      assertLanes(
          [](const ASizeT i) {
            return i / 2 + 1;
          },
          v_i16_8(swizzle16<0, 0, 1, 1, 2, 2, 3, 3>(given.components)), L"lower lanes twice", LINE_INFO()
      );
    }

    TEST_METHOD(broadcasts16BitLanes) {
      const auto given = lanesOf<v_i16_8>([](const ASizeT i) {
        return i + 1;
      });
      forEachIndex<8>([&]<ASizeT Index>() {
        assertLanes(
            [](ASizeT) {
              return Index + 1;
            },
            v_i16_8(broadcast16<Index>(given.components)), L"broadcast16", LINE_INFO()
        );
      });
    }

    TEST_METHOD(swizzles8BitLanes) {
      const auto given = lanesOf<v_i8_16>([](const ASizeT i) {
        return i + 1;
      });
      assertLanes(
          [](const ASizeT i) {
            return (15 - i) + 1;
          },
          v_i8_16(swizzle8<15, 14, 13, 12, 11, 10, 9, 8, 7, 6, 5, 4, 3, 2, 1, 0>(given.components)), L"reversed",
          LINE_INFO()
      );
      assertLanes(
          [](const ASizeT i) {
            return (i + 3) % 16 + 1;
          },
          v_i8_16(swizzle8<3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 0, 1, 2>(given.components)), L"rotated",
          LINE_INFO()
      );
      assertLanes(
          [](const ASizeT i) {
            return i / 2 + 1;
          },
          v_i8_16(swizzle8<0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7>(given.components)), L"lower lanes twice",
          LINE_INFO()
      );
    }

    TEST_METHOD(broadcasts8BitLanes) {
      const auto given = lanesOf<v_i8_16>([](const ASizeT i) {
        return i + 1;
      });
      forEachIndex<16>([&]<ASizeT Index>() {
        assertLanes(
            [](ASizeT) {
              return Index + 1;
            },
            v_i8_16(broadcast8<Index>(given.components)), L"broadcast8", LINE_INFO()
        );
      });
    }
  };
}
