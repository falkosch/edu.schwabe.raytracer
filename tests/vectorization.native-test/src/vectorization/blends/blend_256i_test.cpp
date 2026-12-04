#include "vectorization_tests.h"

namespace vectorization::test {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
  TEST_CLASS(Blend256iTest) {
  public:
    TEST_METHOD(blends16BitLanes) {
      const auto a = lanesOf<v_i16_16>([](const ASizeT i) {
        return i + 1;
      });
      const auto b = lanesOf<v_i16_16>([](const ASizeT i) {
        return i + 65;
      });
      assertLanes(
          []([[maybe_unused]] const ASizeT i) {
            return false ? i + 65 : i + 1;
          },
          std::bit_cast<v_i16_16>(
              blend16<
                  false, false, false, false, false, false, false, false, false, false, false, false, false, false,
                  false, false>(std::bit_cast<PackedInts_256>(a), std::bit_cast<PackedInts_256>(b))
          ),
          L"none", LINE_INFO()
      );
      assertLanes(
          []([[maybe_unused]] const ASizeT i) {
            return true ? i + 65 : i + 1;
          },
          std::bit_cast<v_i16_16>(
              blend16<true, true, true, true, true, true, true, true, true, true, true, true, true, true, true, true>(
                  std::bit_cast<PackedInts_256>(a), std::bit_cast<PackedInts_256>(b)
              )
          ),
          L"all", LINE_INFO()
      );
      assertLanes(
          []([[maybe_unused]] const ASizeT i) {
            return i % 2 == 1 ? i + 65 : i + 1;
          },
          std::bit_cast<v_i16_16>(
              blend16<
                  false, true, false, true, false, true, false, true, false, true, false, true, false, true, false,
                  true>(std::bit_cast<PackedInts_256>(a), std::bit_cast<PackedInts_256>(b))
          ),
          L"odd lanes", LINE_INFO()
      );
      assertLanes(
          []([[maybe_unused]] const ASizeT i) {
            return (i < 3 || i == 14) ? i + 65 : i + 1;
          },
          std::bit_cast<v_i16_16>(
              blend16<
                  true, true, true, false, false, false, false, false, false, false, false, false, false, false, true,
                  false>(std::bit_cast<PackedInts_256>(a), std::bit_cast<PackedInts_256>(b))
          ),
          L"some lanes", LINE_INFO()
      );
    }

    TEST_METHOD(blends8BitLanes) {
      const auto a = lanesOf<v_i8_32>([](const ASizeT i) {
        return i + 1;
      });
      const auto b = lanesOf<v_i8_32>([](const ASizeT i) {
        return i + 65;
      });
      assertLanes(
          []([[maybe_unused]] const ASizeT i) {
            return false ? i + 65 : i + 1;
          },
          std::bit_cast<v_i8_32>(
              blend8<
                  false, false, false, false, false, false, false, false, false, false, false, false, false, false,
                  false, false, false, false, false, false, false, false, false, false, false, false, false, false,
                  false, false, false, false>(std::bit_cast<PackedInts_256>(a), std::bit_cast<PackedInts_256>(b))
          ),
          L"none", LINE_INFO()
      );
      assertLanes(
          []([[maybe_unused]] const ASizeT i) {
            return true ? i + 65 : i + 1;
          },
          std::bit_cast<v_i8_32>(
              blend8<
                  true, true, true, true, true, true, true, true, true, true, true, true, true, true, true, true, true,
                  true, true, true, true, true, true, true, true, true, true, true, true, true, true, true>(
                  std::bit_cast<PackedInts_256>(a), std::bit_cast<PackedInts_256>(b)
              )
          ),
          L"all", LINE_INFO()
      );
      assertLanes(
          []([[maybe_unused]] const ASizeT i) {
            return i % 2 == 1 ? i + 65 : i + 1;
          },
          std::bit_cast<v_i8_32>(
              blend8<
                  false, true, false, true, false, true, false, true, false, true, false, true, false, true, false,
                  true, false, true, false, true, false, true, false, true, false, true, false, true, false, true,
                  false, true>(std::bit_cast<PackedInts_256>(a), std::bit_cast<PackedInts_256>(b))
          ),
          L"odd lanes", LINE_INFO()
      );
      assertLanes(
          []([[maybe_unused]] const ASizeT i) {
            return (i < 3 || i == 30) ? i + 65 : i + 1;
          },
          std::bit_cast<v_i8_32>(
              blend8<
                  true, true, true, false, false, false, false, false, false, false, false, false, false, false, false,
                  false, false, false, false, false, false, false, false, false, false, false, false, false, false,
                  false, true, false>(std::bit_cast<PackedInts_256>(a), std::bit_cast<PackedInts_256>(b))
          ),
          L"some lanes", LINE_INFO()
      );
    }
  };
#endif
}
