#include "vectorization_tests.h"

namespace vectorization::test {
  TEST_CLASS(v_f64_8_BlendsTest) {
  public:
    TEST_METHOD(blendsBySelectors) {
      const v_f64_8 a(
          Float_64{1}, Float_64{2}, Float_64{3}, Float_64{4}, Float_64{5}, Float_64{6}, Float_64{7}, Float_64{8}
      );
      const auto b = -a;
      forEachIndex<256>([&]<ASizeT Bits>() {
        const auto actual = [&]<ASizeT... I>(std::index_sequence<I...>) {
          return blend<(Bits >> I & 1) != 0 ...>(a, b);
        }(std::make_index_sequence<v_f64_8::SIZE>{});
        assertLanes(
            [&](const ASizeT i) {
              return (Bits >> i & 1) != 0 ? b[i] : a[i];
            },
            actual, L"blend", LINE_INFO()
        );
      });
    }

    TEST_METHOD(blendsByMasks) {
      const v_f64_8 a(
          Float_64{1}, Float_64{2}, Float_64{3}, Float_64{4}, Float_64{5}, Float_64{6}, Float_64{7}, Float_64{8}
      );
      const auto b = -a;
      for (auto bits = 0; bits < 256; ++bits) {
        const auto selected = [&](const ASizeT i) {
          return (bits >> i & 1) != 0;
        };
        const auto mask = lanesOf<v_i64_8>([&](const ASizeT i) {
          return laneMask(selected(i));
        });
        const auto expected = [&](const ASizeT i) {
          return selected(i) ? b[i] : a[i];
        };
        assertLanes(expected, blendMasked(a, b, mask), L"blendMasked", LINE_INFO());
        // the sign bit alone counts
        const auto signs = lanesOf<v_f64_8>([&](const ASizeT i) {
          return selected(i) ? -0.0 : 3.0;
        });
        assertLanes(expected, blendMasked(a, b, signs), L"blendMasked by signs", LINE_INFO());
      }
    }
  };
}
