#include "vectorization_tests.h"

namespace vectorization::test {
  TEST_CLASS(v_ui64_8_BlendsTest) {
  public:
    TEST_METHOD(blendsBySelectors) {
      const v_ui64_8 a(UInt_64{1}, UInt_64{2}, UInt_64{3}, UInt_64{4}, UInt_64{5}, UInt_64{6}, UInt_64{7}, UInt_64{8});
      const auto b = a * v_ui64_8(UInt_64{10});
      forEachIndex<256>([&]<ASizeT Bits>() {
        const auto actual = [&]<ASizeT... I>(std::index_sequence<I...>) {
          return blend<(Bits >> I & 1) != 0 ...>(a, b);
        }(std::make_index_sequence<v_ui64_8::SIZE>{});
        assertLanes(
            [&](const ASizeT i) {
              return (Bits >> i & 1) != 0 ? b[i] : a[i];
            },
            actual, L"blend", LINE_INFO()
        );
      });
    }

    TEST_METHOD(blendsByMasks) {
      const v_ui64_8 a(UInt_64{1}, UInt_64{2}, UInt_64{3}, UInt_64{4}, UInt_64{5}, UInt_64{6}, UInt_64{7}, UInt_64{8});
      const auto b = a * v_ui64_8(UInt_64{10});
      for (auto bits = 0; bits < 256; ++bits) {
        const auto selected = [&](const ASizeT i) {
          return (bits >> i & 1) != 0;
        };
        const auto mask = lanesOf<v_ui64_8>([&](const ASizeT i) {
          return laneMask(selected(i));
        });
        const auto expected = [&](const ASizeT i) {
          return selected(i) ? b[i] : a[i];
        };
        assertLanes(expected, blendMasked(a, b, mask), L"blendMasked", LINE_INFO());
      }
    }
  };
}
