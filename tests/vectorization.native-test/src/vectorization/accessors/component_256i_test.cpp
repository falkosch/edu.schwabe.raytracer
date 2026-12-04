#include "vectorization_tests.h"

namespace vectorization::test {
#if VECTORIZATION_INTRINSICS_LEVEL >= VECTORIZATION_AVX
  TEST_CLASS(Component256iTest) {
  public:
    TEST_METHOD(readsComponentsOf8BitLanes) {
      const auto given = lanesOf<v_i8_32>([](const ASizeT i) {
        return i % 2 == 0 ? 1 + i : ~i;
      });
      forEachIndex<32>([&]<ASizeT Index>() {
        Assert::IsTrue(
            given[Index] == component8<Index>(std::bit_cast<PackedInts_256>(given)), L"component8", LINE_INFO()
        );
      });
    }

    TEST_METHOD(readsComponentsOf16BitLanes) {
      const auto given = lanesOf<v_i16_16>([](const ASizeT i) {
        return i % 2 == 0 ? 1001 + i : ~i;
      });
      forEachIndex<16>([&]<ASizeT Index>() {
        Assert::IsTrue(
            given[Index] == component16<Index>(std::bit_cast<PackedInts_256>(given)), L"component16", LINE_INFO()
        );
      });
    }
  };
#endif
}
