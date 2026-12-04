#include "vectorization_tests.h"

namespace vectorization::test {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
  TEST_CLASS(ReplaceComponent256iTest) {
  public:
    TEST_METHOD(replacesComponentsOf8BitLanes) {
      const auto given = lanesOf<v_i8_32>([](const ASizeT i) {
        return i % 2 == 0 ? 1 + i : ~i;
      });
      forEachIndex<32>([&]<ASizeT Index>() {
        assertLanes(
            [&](const ASizeT i) {
              return i == Index ? Int_8{-99} : given[i];
            },
            std::bit_cast<v_i8_32>(replaceComponent8<Index>(std::bit_cast<PackedInts_256>(given), Int_8{-99})),
            L"replaceComponent8", LINE_INFO()
        );
      });
    }

    TEST_METHOD(replacesComponentsOf16BitLanes) {
      const auto given = lanesOf<v_i16_16>([](const ASizeT i) {
        return i % 2 == 0 ? 1001 + i : ~i;
      });
      forEachIndex<16>([&]<ASizeT Index>() {
        assertLanes(
            [&](const ASizeT i) {
              return i == Index ? Int_16{-999} : given[i];
            },
            std::bit_cast<v_i16_16>(replaceComponent16<Index>(std::bit_cast<PackedInts_256>(given), Int_16{-999})),
            L"replaceComponent16", LINE_INFO()
        );
      });
    }
  };
#endif
}
