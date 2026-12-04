#include "vectorization_tests.h"

namespace vectorization::test {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
  TEST_CLASS(Swizzle256iTest) {
  public:
    TEST_METHOD(swizzles16BitLanesWithinTheHalves) {
      const auto given = lanesOf<v_i16_16>([](const ASizeT i) {
        return i + 1;
      });
      assertLanes(
          [](const ASizeT i) {
            return i / 8 * 8 + (7 - i % 8) + 1;
          },
          std::bit_cast<v_i16_16>(swizzle16<7, 6, 5, 4, 3, 2, 1, 0>(std::bit_cast<PackedInts_256>(given))), L"reversed",
          LINE_INFO()
      );
      assertLanes(
          [](const ASizeT i) {
            return i / 8 * 8 + (i % 8 + 3) % 8 + 1;
          },
          std::bit_cast<v_i16_16>(swizzle16<3, 4, 5, 6, 7, 0, 1, 2>(std::bit_cast<PackedInts_256>(given))), L"rotated",
          LINE_INFO()
      );
      assertLanes(
          [](const ASizeT i) {
            return i / 8 * 8 + i % 8 / 2 + 1;
          },
          std::bit_cast<v_i16_16>(swizzle16<0, 0, 1, 1, 2, 2, 3, 3>(std::bit_cast<PackedInts_256>(given))),
          L"lower lanes twice", LINE_INFO()
      );
    }

    TEST_METHOD(broadcasts16BitLanes) {
      const auto given = lanesOf<v_i16_16>([](const ASizeT i) {
        return i + 1;
      });
      forEachIndex<16>([&]<ASizeT Index>() {
        assertLanes(
            [](ASizeT) {
              return Index + 1;
            },
            std::bit_cast<v_i16_16>(broadcast16<Index>(std::bit_cast<PackedInts_256>(given))), L"broadcast16",
            LINE_INFO()
        );
      });
    }

    TEST_METHOD(swizzles8BitLanesWithinTheHalves) {
      const auto given = lanesOf<v_i8_32>([](const ASizeT i) {
        return i + 1;
      });
      assertLanes(
          [](const ASizeT i) {
            return i / 16 * 16 + (15 - i % 16) + 1;
          },
          std::bit_cast<v_i8_32>(
              swizzle8<15, 14, 13, 12, 11, 10, 9, 8, 7, 6, 5, 4, 3, 2, 1, 0>(std::bit_cast<PackedInts_256>(given))
          ),
          L"reversed", LINE_INFO()
      );
      assertLanes(
          [](const ASizeT i) {
            return i / 16 * 16 + (i % 16 + 3) % 16 + 1;
          },
          std::bit_cast<v_i8_32>(
              swizzle8<3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 0, 1, 2>(std::bit_cast<PackedInts_256>(given))
          ),
          L"rotated", LINE_INFO()
      );
      assertLanes(
          [](const ASizeT i) {
            return i / 16 * 16 + i % 16 / 2 + 1;
          },
          std::bit_cast<v_i8_32>(
              swizzle8<0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7>(std::bit_cast<PackedInts_256>(given))
          ),
          L"lower lanes twice", LINE_INFO()
      );
    }

    TEST_METHOD(broadcasts8BitLanes) {
      const auto given = lanesOf<v_i8_32>([](const ASizeT i) {
        return i + 1;
      });
      forEachIndex<32>([&]<ASizeT Index>() {
        assertLanes(
            [](ASizeT) {
              return Index + 1;
            },
            std::bit_cast<v_i8_32>(broadcast8<Index>(std::bit_cast<PackedInts_256>(given))), L"broadcast8", LINE_INFO()
        );
      });
    }
  };
#endif
}
