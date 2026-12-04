#include "vectorization_tests.h"

namespace vectorization::test {
  TEST_CLASS(v_i64_8_SwizzlesTest) {
  public:
    TEST_METHOD(swizzlesBothHalvesByTheIndicesWithinTheHalf) {
      const v_i64_8 given(Int_64{1}, Int_64{2}, Int_64{3}, Int_64{4}, Int_64{5}, Int_64{6}, Int_64{7}, Int_64{8});
      forEachIndex<256>([&]<ASizeT Code>() {
        const std::array<ASizeT, 4> indices{Code & 3, Code >> 2 & 3, Code >> 4 & 3, Code >> 6};
        assertLanes(
            [&](const ASizeT i) {
              return given[i / 4 * 4 + indices[i % 4]];
            },
            swizzle<(Code & 3), (Code >> 2 & 3), (Code >> 4 & 3), (Code >> 6)>(given), L"swizzle", LINE_INFO()
        );
      });
    }

    TEST_METHOD(namesSwizzles) {
      const v_i64_8 given(Int_64{1}, Int_64{2}, Int_64{3}, Int_64{4}, Int_64{5}, Int_64{6}, Int_64{7}, Int_64{8});
      const auto expect = [&](const std::array<ASizeT, 4> &indices, const v_i64_8 &actual,
                              const wchar_t *const message) {
        assertLanes(
            [&](const ASizeT i) {
              return given[i / 4 * 4 + indices[i % 4]];
            },
            actual, message, LINE_INFO()
        );
      };
      expect({0, 0, 0, 0}, xxxx(given), L"xxxx");
      expect({1, 1, 1, 1}, yyyy(given), L"yyyy");
      expect({2, 2, 2, 2}, zzzz(given), L"zzzz");
      expect({3, 3, 3, 3}, wwww(given), L"wwww");
      expect({0, 0, 1, 1}, xxyy(given), L"xxyy");
      expect({0, 1, 0, 1}, xyxy(given), L"xyxy");
      expect({1, 1, 3, 3}, yyww(given), L"yyww");
      expect({2, 2, 3, 3}, zzww(given), L"zzww");
      expect({2, 3, 2, 3}, zwzw(given), L"zwzw");
    }
  };
}
